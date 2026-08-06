#!/bin/sh
# SD mux 测试 (mode=sd_mux_v2)：YUV / VENC 可单独或同时录制
#
# 用法:
#   ./vpss_yuv_record_test.sh yuv [skip|auto] [秒]
#       YUV 固定只录 och0（ISP/VPSS 主码流清晰度）
#       skip 省略或 auto：先 dd 测 SD 写速，再算默认间隔帧
#       秒=0：一直录，Ctrl+C 停止（也可: echo och0=0 > ctrl）
#   ./vpss_yuv_record_test.sh venc [秒]
#       秒=0：一直录主码流到 /mnt/sd/venc_chn0_*.h265，Ctrl+C 停止
#   ./vpss_yuv_record_test.sh both [skip|auto] [秒]
#       同时录 och0 YUV + venc0（并发写盘，非帧对齐）
#       both 模式算 skip 时会预留约 1.5MB/s 给 VENC
#
# 例:
#   ./vpss_yuv_record_test.sh yuv 30
#   ./vpss_yuv_record_test.sh yuv 0
#   ./vpss_yuv_record_test.sh yuv auto 30
#   ./vpss_yuv_record_test.sh yuv 20 30
#   ./vpss_yuv_record_test.sh venc 30
#   ./vpss_yuv_record_test.sh both 30
#   ./vpss_yuv_record_test.sh both auto 0
#   ./vpss_yuv_record_test.sh both 20 60
#
# 烧录后 status 必须出现 mode=sd_mux_v2

CTRL=/mnt/sd/vpss_yuv_record.ctrl
STATUS=/mnt/sd/vpss_yuv_record.status
SD_DIR=/mnt/sd
DD_TEST_FILE="$SD_DIR/sd_write_test.bin"
DD_COUNT_MB=256
# 4K NV21: 3840*2160*1.5 ≈ 12.4416 MB；传感器按 30fps；写速留 80% 余量
FRAME_MB_X100=1244
ASSUME_FPS=30
BW_MARGIN_PCT=80
# both 模式给 VENC 预留约 1.5 MB/s（H.265 CBR ~8Mbps ≈ 1MB/s，再留余量）
VENC_RESERVE_MBPS_X10=15
SKIP_MIN=1
SKIP_MAX=300

MODE=${1:-yuv}

echo "==== SD mux record test (sd_mux_v2) ===="

# 解析 busybox/GNU dd 速率行，兼容 "27.0MB/s" 与 "27.0 MB/s"
# 输出到全局: PARSE_MBPS_X10, PARSE_SEC_X1000
parse_dd_speed_line() {
    _TXT=$1
    PARSE_MBPS_X10=0
    PARSE_SEC_X1000=0

    # seconds: "copied, 9.469306 seconds,"
    _SEC=$(echo "$_TXT" | sed -n 's/.*copied, \([0-9][0-9]*\.[0-9]*\) seconds,.*/\1/p' | tail -n 1)
    if [ -z "$_SEC" ]; then
        _SEC=$(echo "$_TXT" | sed -n 's/.*copied, \([0-9][0-9]*\) seconds,.*/\1/p' | tail -n 1)
    fi
    if [ -n "$_SEC" ]; then
        _SINT=${_SEC%.*}
        _SFRAC=${_SEC#*.}
        if [ "$_SEC" = "$_SINT" ]; then
            PARSE_SEC_X1000=$((_SINT * 1000))
        else
            # 取小数点后最多 3 位（板端无 cut，用 sed）
            _SFRAC3=$(echo "${_SFRAC}000" | sed 's/^\([0-9][0-9][0-9]\).*/\1/')
            case "$_SFRAC3" in
                *[!0-9]*) _SFRAC3=0 ;;
            esac
            # 去掉前导零，避免按八进制解析
            _SFRAC3=$(echo "$_SFRAC3" | sed 's/^0*\([0-9]\)/\1/;s/^$/0/')
            PARSE_SEC_X1000=$((_SINT * 1000 + _SFRAC3))
        fi
    fi

    _SPD=""
    _UNIT=MB
    # 允许数字与单位之间 0~N 个空格（busybox: 27.0MB/s）
    _SPD=$(echo "$_TXT" | sed -n 's/.*, \([0-9][0-9]*\.[0-9]*\) *MB\/s.*/\1/p' | tail -n 1)
    if [ -z "$_SPD" ]; then
        _SPD=$(echo "$_TXT" | sed -n 's/.*, \([0-9][0-9]*\) *MB\/s.*/\1/p' | tail -n 1)
    fi
    if [ -z "$_SPD" ]; then
        _SPD=$(echo "$_TXT" | sed -n 's/.* \([0-9][0-9]*\.[0-9]*\) *MB\/s.*/\1/p' | tail -n 1)
    fi
    if [ -z "$_SPD" ]; then
        _SPD=$(echo "$_TXT" | sed -n 's/.* \([0-9][0-9]*\) *MB\/s.*/\1/p' | tail -n 1)
    fi
    if [ -z "$_SPD" ]; then
        _SPD=$(echo "$_TXT" | sed -n 's/.*, \([0-9][0-9]*\.[0-9]*\) *MiB\/s.*/\1/p' | tail -n 1)
        [ -n "$_SPD" ] && _UNIT=MiB
    fi
    if [ -z "$_SPD" ]; then
        _SPD=$(echo "$_TXT" | sed -n 's/.* \([0-9][0-9]*\.[0-9]*\) *MiB\/s.*/\1/p' | tail -n 1)
        [ -n "$_SPD" ] && _UNIT=MiB
    fi

    if [ -n "$_SPD" ]; then
        _INT=${_SPD%.*}
        _FRAC=${_SPD#*.}
        if [ "$_SPD" = "$_INT" ]; then
            PARSE_MBPS_X10=$((_INT * 10))
        else
            _FRAC1=$(echo "$_FRAC" | sed 's/^\([0-9]\).*/\1/')
            case "$_FRAC1" in
                [0-9]) ;;
                *) _FRAC1=0 ;;
            esac
            PARSE_MBPS_X10=$((_INT * 10 + _FRAC1))
        fi
        if [ "$_UNIT" = "MiB" ]; then
            PARSE_MBPS_X10=$((PARSE_MBPS_X10 * 105 / 100))
        fi
    elif [ "$PARSE_SEC_X1000" -gt 0 ]; then
        # 256 MiB * 10000 / sec_x1000 ≈ MB/s * 10（按十进制 MB 近似）
        PARSE_MBPS_X10=$((DD_COUNT_MB * 10000 / PARSE_SEC_X1000))
    fi
}

# -------- SD 写速：dd + fsync，并估算读速 --------
measure_sd_bw() {
    SD_WRITE_MBPS=0
    SD_READ_MBPS=0
    SD_WRITE_MBPS_X10=0

    if [ ! -d "$SD_DIR" ]; then
        echo "错误: $SD_DIR 不存在"
        return 1
    fi

    echo "---- SD write benchmark ----"
    echo "dd if=/dev/zero of=$DD_TEST_FILE bs=1M count=$DD_COUNT_MB conv=fsync"
    rm -f "$DD_TEST_FILE"

    DD_ERR=$(dd if=/dev/zero of="$DD_TEST_FILE" bs=1M count="$DD_COUNT_MB" conv=fsync 2>&1)
    DD_RET=$?
    echo "$DD_ERR"

    if [ "$DD_RET" -ne 0 ]; then
        echo "错误: dd 写测失败"
        rm -f "$DD_TEST_FILE"
        return 1
    fi

    parse_dd_speed_line "$DD_ERR"
    SD_WRITE_MBPS_X10=$PARSE_MBPS_X10
    if [ "$SD_WRITE_MBPS_X10" -le 0 ]; then
        echo "错误: 无法解析写速（dd 输出异常）"
        rm -f "$DD_TEST_FILE"
        return 1
    fi
    # 异常值保护：fsync 写速不可能接近内存带宽
    if [ "$SD_WRITE_MBPS_X10" -gt 800 ]; then
        echo "警告: 解析写速异常 ${SD_WRITE_MBPS_X10}x0.1MB/s，回退用 dd 耗时重算"
        if [ "$PARSE_SEC_X1000" -gt 0 ]; then
            SD_WRITE_MBPS_X10=$((DD_COUNT_MB * 10000 / PARSE_SEC_X1000))
        fi
    fi

    SD_WRITE_MBPS=$((SD_WRITE_MBPS_X10 / 10))
    SD_WRITE_FRAC=$((SD_WRITE_MBPS_X10 % 10))
    if [ "$PARSE_SEC_X1000" -gt 0 ]; then
        echo "SD write ≈ ${SD_WRITE_MBPS}.${SD_WRITE_FRAC} MB/s (fsync, ${DD_COUNT_MB}MiB, dd_time=${PARSE_SEC_X1000}ms)"
    else
        echo "SD write ≈ ${SD_WRITE_MBPS}.${SD_WRITE_FRAC} MB/s (fsync, ${DD_COUNT_MB}MiB)"
    fi

    echo "---- SD read benchmark ----"
    DD_RERR=$(dd if="$DD_TEST_FILE" of=/dev/null bs=1M count="$DD_COUNT_MB" 2>&1)
    echo "$DD_RERR"
    parse_dd_speed_line "$DD_RERR"
    if [ "$PARSE_MBPS_X10" -gt 0 ]; then
        echo "SD read ≈ $((PARSE_MBPS_X10/10)).$((PARSE_MBPS_X10%10)) MB/s"
    else
        echo "SD read: (无法解析)"
    fi

    rm -f "$DD_TEST_FILE"
    sync

    if [ "$SD_WRITE_MBPS_X10" -le 0 ]; then
        echo "错误: 无法得到有效写速"
        return 1
    fi
    return 0
}

# skip = ceil( FPS * frame_MB / (write_MBps * margin - venc_reserve) )
# RESERVE_VENC=1 时从可用带宽中减去 VENC 预留
calc_skip_from_write_bw() {
    RESERVE_VENC=${1:-0}
    USABLE_X10=$((SD_WRITE_MBPS_X10 * BW_MARGIN_PCT / 100))
    if [ "$RESERVE_VENC" = "1" ]; then
        if [ "$USABLE_X10" -gt "$VENC_RESERVE_MBPS_X10" ]; then
            USABLE_X10=$((USABLE_X10 - VENC_RESERVE_MBPS_X10))
            echo "calc: reserve venc ≈ $((VENC_RESERVE_MBPS_X10/10)).$((VENC_RESERVE_MBPS_X10%10))MB/s for concurrent H.265"
        else
            USABLE_X10=1
            echo "警告: SD 写速过低，VENC 预留后可用带宽几乎为 0"
        fi
    fi
    [ "$USABLE_X10" -lt 1 ] && USABLE_X10=1

    # save_fps_x100 = usable_MBps * 10000 / frame_MB_x100
    # usable_MBps_x10 / 10 * 10000 / 1244 = usable_x10 * 1000 / 1244
    SAVE_FPS_X100=$((USABLE_X10 * 1000 / FRAME_MB_X100))
    if [ "$SAVE_FPS_X100" -le 0 ]; then
        CALC_SKIP=$SKIP_MAX
    else
        # ceil(ASSUME_FPS * 100 / SAVE_FPS_X100)
        CALC_SKIP=$(( (ASSUME_FPS * 100 + SAVE_FPS_X100 - 1) / SAVE_FPS_X100 ))
    fi
    [ "$CALC_SKIP" -lt "$SKIP_MIN" ] && CALC_SKIP=$SKIP_MIN
    [ "$CALC_SKIP" -gt "$SKIP_MAX" ] && CALC_SKIP=$SKIP_MAX

    EST_SAVE_FPS_X10=$((SAVE_FPS_X100 / 10))
    echo "calc: write=${SD_WRITE_MBPS}.${SD_WRITE_FRAC}MB/s * ${BW_MARGIN_PCT}% → usable≈$((USABLE_X10/10)).$((USABLE_X10%10))MB/s"
    echo "calc: 4K NV21 12.44MB @ ${ASSUME_FPS}fps → skip=$CALC_SKIP (≈$((EST_SAVE_FPS_X10/10)).$((EST_SAVE_FPS_X10%10)) fps save)"
}

wait_yuv_queue_drain() {
    i=0
    while [ "$i" -lt 15 ]; do
        sleep 1
        i=$((i + 1))
        QLINE=$(sed -n '/q=/p' "$STATUS" 2>/dev/null | tail -n 1)
        case "$QLINE" in
            *'q=0/'*) break ;;
        esac
    done
}

show_result() {
    echo "---- status ----"
    cat "$STATUS" 2>/dev/null || echo "(no status)"
    echo "---- yuv (och0) ----"
    ls -lh /mnt/sd/vpss_och0_*.yuv 2>/dev/null || echo "(no och0 yuv)"
    echo "---- venc ----"
    ls -lh /mnt/sd/venc_chn0_* 2>/dev/null || echo "(no venc files)"
    echo "==== done ===="
}

parse_yuv_args() {
    # 参数形态:
    #   yuv|both                     → auto skip, 10s
    #   yuv|both 0                   → auto skip, 一直录
    #   yuv|both 30                  → auto skip, 30s
    #   yuv|both auto 30             → auto skip, 30s
    #   yuv|both 20 30               → 强制 skip=20, 30s
    SKIP_MODE=auto
    SKIP=""
    DURATION=10

    ARG2=${2:-}
    ARG3=${3:-}
    ARG4=${4:-}

    if [ -z "$ARG2" ] || [ "$ARG2" = "auto" ]; then
        SKIP_MODE=auto
        DURATION=${ARG3:-10}
    elif [ -n "$ARG4" ]; then
        SKIP_MODE=manual
        SKIP=$ARG2
        DURATION=$ARG3
    elif [ -n "$ARG3" ]; then
        if [ "$ARG3" = "0" ] || [ "$ARG3" = "1" ] || [ "$ARG3" = "2" ]; then
            SKIP_MODE=auto
            DURATION=$ARG2
            if [ "$ARG3" != "0" ]; then
                echo "警告: YUV 清晰度链路固定只录 och0，忽略通道=$ARG3"
            fi
        else
            SKIP_MODE=manual
            SKIP=$ARG2
            DURATION=$ARG3
        fi
    else
        SKIP_MODE=auto
        DURATION=$ARG2
    fi

    if [ -n "$ARG4" ] && [ "$ARG4" != "0" ]; then
        echo "警告: YUV 固定只录 och0，忽略通道=$ARG4"
    fi
}

# -------- venc only --------
if [ "$MODE" = "venc" ] || [ "$MODE" = "venc0" ]; then
    DURATION=${2:-10}
    if [ "$DURATION" -eq 0 ] 2>/dev/null; then
        echo "mode=venc0 duration=0 (forever until Ctrl+C; expect active=venc mode=sd_mux_v2)"
    else
        echo "mode=venc0 duration=${DURATION}s (expect active=venc mode=sd_mux_v2)"
    fi
    echo "all=0" > "$CTRL"
    sleep 1
    echo "venc0=1" > "$CTRL"

    REC_STOP=0
    on_venc_stop() {
        REC_STOP=1
        echo ""
        echo "stop signal received, stopping venc0..."
    }
    if [ "$DURATION" -eq 0 ] 2>/dev/null; then
        echo "recording venc0... (forever; Ctrl+C to stop, or: echo venc0=0 > $CTRL)"
        echo "format: Annex-B H.265 elementary (.h265), same packs as RTSP"
        trap 'on_venc_stop' INT TERM
        STARTED=0
        while [ "$REC_STOP" -eq 0 ]; do
            EN=$(sed -n 's/^venc0=\([01]\).*/\1/p' "$STATUS" 2>/dev/null)
            if [ "$EN" = "1" ]; then
                STARTED=1
            fi
            if [ "$STARTED" = "1" ] && [ "$EN" = "0" ]; then
                echo "detected venc0=0 in status, stopping..."
                break
            fi
            if [ -f "$CTRL" ]; then
                case "$(cat "$CTRL" 2>/dev/null)" in
                    *"venc0=0"*) break ;;
                    *"both=0"*) break ;;
                    *"all=0"*) break ;;
                esac
            fi
            sleep 1
        done
        trap - INT TERM
    else
        echo "recording venc0... (${DURATION}s)"
        echo "format: Annex-B H.265 elementary (.h265), same packs as RTSP"
        sleep "$DURATION"
    fi
    echo "venc0=0" > "$CTRL"
    sleep 1
    show_result
    exit 0
fi

# -------- both: yuv och0 + venc0 --------
if [ "$MODE" = "both" ]; then
    parse_yuv_args "$@"
    measure_sd_bw || exit 1
    calc_skip_from_write_bw 1

    if [ "$SKIP_MODE" = "manual" ]; then
        if [ "$SKIP" -lt "$SKIP_MIN" ] 2>/dev/null || [ "$SKIP" -gt "$SKIP_MAX" ] 2>/dev/null; then
            echo "错误: skip 范围 ${SKIP_MIN}~${SKIP_MAX}, 当前=$SKIP"
            exit 1
        fi
        echo "skip: manual=$SKIP (recommended from SD=$CALC_SKIP)"
    else
        SKIP=$CALC_SKIP
        echo "skip: auto=$SKIP (from SD write benchmark, both-mode)"
    fi

    EST_YUV_BW_X10=$((FRAME_MB_X100 * ASSUME_FPS * 10 / SKIP / 100))
    if [ "$DURATION" -eq 0 ] 2>/dev/null; then
        echo "mode=both och0+venc0 skip=$SKIP duration=0 (forever until Ctrl+C)"
    else
        echo "mode=both och0+venc0 skip=$SKIP duration=${DURATION}s"
    fi
    echo "expect status active=both mode=sd_mux_v2 est_yuv≈$((EST_YUV_BW_X10/10)).$((EST_YUV_BW_X10%10))MB/s + venc≈1.0MB/s"
    echo "note: concurrent dump only; not frame-aligned"

    echo "all=0" > "$CTRL"
    sleep 1
    echo "skip=$SKIP" > "$CTRL"
    sleep 1
    echo "both=1" > "$CTRL"

    REC_STOP=0
    on_both_stop() {
        REC_STOP=1
        echo ""
        echo "stop signal received, stopping both..."
    }
    if [ "$DURATION" -eq 0 ] 2>/dev/null; then
        echo "recording both... (forever; Ctrl+C to stop, or: echo both=0 > $CTRL)"
        trap 'on_both_stop' INT TERM
        STARTED=0
        while [ "$REC_STOP" -eq 0 ]; do
            ACT=$(sed -n 's/^active=\([^ ]*\).*/\1/p' "$STATUS" 2>/dev/null | head -n 1)
            if [ "$ACT" = "both" ]; then
                STARTED=1
            fi
            if [ "$STARTED" = "1" ] && [ "$ACT" = "idle" ]; then
                echo "detected active=idle in status, stopping..."
                break
            fi
            if [ -f "$CTRL" ]; then
                case "$(cat "$CTRL" 2>/dev/null)" in
                    *"both=0"*) break ;;
                    *"all=0"*) break ;;
                esac
            fi
            sleep 1
        done
        trap - INT TERM
    else
        echo "recording both... (${DURATION}s)"
        sleep "$DURATION"
    fi
    echo "both=0" > "$CTRL"
    wait_yuv_queue_drain
    show_result
    exit 0
fi

# -------- YUV only：固定 och0；先测 SD，再定 skip --------
if [ "$MODE" != "yuv" ]; then
    # legacy: ./script.sh 20 10 0
    set -- yuv "$@"
    MODE=yuv
fi

parse_yuv_args "$@"
measure_sd_bw || exit 1
calc_skip_from_write_bw 0

if [ "$SKIP_MODE" = "manual" ]; then
    if [ "$SKIP" -lt "$SKIP_MIN" ] 2>/dev/null || [ "$SKIP" -gt "$SKIP_MAX" ] 2>/dev/null; then
        echo "错误: skip 范围 ${SKIP_MIN}~${SKIP_MAX}, 当前=$SKIP"
        exit 1
    fi
    echo "skip: manual=$SKIP (recommended from SD=$CALC_SKIP)"
else
    SKIP=$CALC_SKIP
    echo "skip: auto=$SKIP (from SD write benchmark)"
fi

EST_YUV_BW_X10=$((FRAME_MB_X100 * ASSUME_FPS * 10 / SKIP / 100))
if [ "$DURATION" -eq 0 ] 2>/dev/null; then
    echo "mode=yuv och0-only skip=$SKIP duration=0 (forever until Ctrl+C)"
else
    echo "mode=yuv och0-only skip=$SKIP duration=${DURATION}s"
fi
echo "expect status active=yuv mode=sd_mux_v2 est_yuv≈$((EST_YUV_BW_X10/10)).$((EST_YUV_BW_X10%10))MB/s"

echo "all=0" > "$CTRL"
sleep 1
echo "skip=$SKIP" > "$CTRL"
sleep 1
echo "och0=1" > "$CTRL"

REC_STOP=0
on_rec_stop() {
    REC_STOP=1
    echo ""
    echo "stop signal received, stopping yuv och0..."
}
if [ "$DURATION" -eq 0 ] 2>/dev/null; then
    echo "recording yuv och0... (forever; Ctrl+C to stop, or: echo och0=0 > $CTRL)"
    trap 'on_rec_stop' INT TERM
    STARTED=0
    while [ "$REC_STOP" -eq 0 ]; do
        EN=$(sed -n 's/^och0=\([01]\).*/\1/p' "$STATUS" 2>/dev/null)
        if [ "$EN" = "1" ]; then
            STARTED=1
        fi
        if [ "$STARTED" = "1" ] && [ "$EN" = "0" ]; then
            echo "detected och0=0 in status, stopping..."
            break
        fi
        if [ -f "$CTRL" ]; then
            case "$(cat "$CTRL" 2>/dev/null)" in
                *"och0=0"*) break ;;
                *"both=0"*) break ;;
                *"all=0"*) break ;;
            esac
        fi
        sleep 1
    done
    trap - INT TERM
else
    echo "recording yuv och0... (${DURATION}s)"
    sleep "$DURATION"
fi
echo "och0=0" > "$CTRL"
wait_yuv_queue_drain
show_result
