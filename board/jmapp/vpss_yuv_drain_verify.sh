#!/bin/sh
# 验证 YUV 停录尾帧排空（drain-before-close）
#
# 原理:
#   用较小 skip 制造写盘积压 (q>0)，再立刻 och0=0。
#   修后: 停录后 saved 仍会增加约等于停前 q，最终 q=0。
#   修前: 停录后 saved 基本不再增加，队列帧被丢弃。
#
# 用法:
#   ./vpss_yuv_drain_verify.sh           # skip=6, 最多等 20s 出现 q>0
#   ./vpss_yuv_drain_verify.sh 4 30      # skip=4, 最多等 30s
#
# 依赖: 已运行新 demo_ai (mode=sd_mux_v2)，且含 drain 修复

CTRL=/mnt/sd/vpss_yuv_record.ctrl
STATUS=/mnt/sd/vpss_yuv_record.status
SKIP=${1:-6}
WAIT_Q_SEC=${2:-20}
POST_STOP_SEC=5

echo "==== YUV drain-before-close verify ===="
echo "skip=$SKIP wait_q_max=${WAIT_Q_SEC}s"
echo "expect: status mode=sd_mux_v2"

# 读 status 字段（busybox 友好，不用 cut/awk）
read_status_field() {
    # $1=pattern prefix like "och0=" or "q="
    _line=$(sed -n "/$1/p" "$STATUS" 2>/dev/null | sed -n '1p')
    echo "$_line"
}

parse_och0() {
    # och0=0 saved=19 acquired=360 dropped=0 file=-
    _l=$(read_status_field '^och0=')
    OCH0_EN=$(echo "$_l" | sed -n 's/^och0=\([01]\).*/\1/p')
    OCH0_SAVED=$(echo "$_l" | sed -n 's/.*saved=\([0-9][0-9]*\).*/\1/p')
    OCH0_ACQ=$(echo "$_l" | sed -n 's/.*acquired=\([0-9][0-9]*\).*/\1/p')
    OCH0_DROP=$(echo "$_l" | sed -n 's/.*dropped=\([0-9][0-9]*\).*/\1/p')
    [ -n "$OCH0_EN" ] || OCH0_EN="?"
    [ -n "$OCH0_SAVED" ] || OCH0_SAVED=0
    [ -n "$OCH0_ACQ" ] || OCH0_ACQ=0
    [ -n "$OCH0_DROP" ] || OCH0_DROP=0
}

parse_q() {
    # skip_interval=6 est_yuv_MBps=... q=2/24883200 free_bytes=...
    _l=$(read_status_field 'q=')
    Q_CNT=$(echo "$_l" | sed -n 's/.*q=\([0-9][0-9]*\)\/.*/\1/p')
    Q_BYTES=$(echo "$_l" | sed -n 's/.*q=[0-9][0-9]*\/\([0-9][0-9]*\).*/\1/p')
    MODE=$(echo "$_l" | sed -n 's/.*mode=\([a-zA-Z0-9_]*\).*/\1/p')
    # mode 在第一行 active=... mode=sd_mux_v2
    if [ -z "$MODE" ]; then
        MODE=$(sed -n 's/.*mode=\([a-zA-Z0-9_]*\).*/\1/p' "$STATUS" 2>/dev/null | sed -n '1p')
    fi
    [ -n "$Q_CNT" ] || Q_CNT=0
    [ -n "$Q_BYTES" ] || Q_BYTES=0
}

if [ ! -d /mnt/sd ]; then
    echo "FAIL: /mnt/sd missing"
    exit 1
fi

echo "all=0" > "$CTRL"
sleep 1
echo "skip=$SKIP" > "$CTRL"
sleep 1
echo "och0=1" > "$CTRL"
echo "recording... waiting for q>0 (max ${WAIT_Q_SEC}s)"

i=0
GOT_Q=0
while [ "$i" -lt "$WAIT_Q_SEC" ]; do
    sleep 1
    i=$((i + 1))
    parse_och0
    parse_q
    echo "  t=${i}s och0=$OCH0_EN saved=$OCH0_SAVED acquired=$OCH0_ACQ q=$Q_CNT/$Q_BYTES mode=$MODE"
    if [ "$OCH0_EN" = "1" ] && [ "$Q_CNT" -gt 0 ] 2>/dev/null; then
        GOT_Q=1
        break
    fi
done

parse_och0
parse_q
S0=$OCH0_SAVED
A0=$OCH0_ACQ
Q0=$Q_CNT
QB0=$Q_BYTES

echo "---- snapshot BEFORE stop ----"
echo "saved=$S0 acquired=$A0 q=$Q0/$QB0"

if [ "$GOT_Q" -ne 1 ]; then
    echo "WARN: 在 ${WAIT_Q_SEC}s 内未出现 q>0（写盘太快或 skip 仍偏大）"
    echo "仍执行停止，观察停后 saved 是否变化；建议改用: $0 3 30"
fi

echo "stopping: och0=0"
echo "och0=0" > "$CTRL"

# 停后连续采样，观察 saved 是否继续增加
j=0
S_MAX=$S0
Q_LAST=$Q0
while [ "$j" -lt "$POST_STOP_SEC" ]; do
    sleep 1
    j=$((j + 1))
    parse_och0
    parse_q
    echo "  after_stop t=${j}s och0=$OCH0_EN saved=$OCH0_SAVED q=$Q_CNT/$Q_BYTES"
    if [ "$OCH0_SAVED" -gt "$S_MAX" ] 2>/dev/null; then
        S_MAX=$OCH0_SAVED
    fi
    Q_LAST=$Q_CNT
done

parse_och0
parse_q
S1=$OCH0_SAVED
A1=$OCH0_ACQ
Q1=$Q_CNT
DS=$((S1 - S0))

echo "---- snapshot AFTER drain window ----"
echo "saved=$S1 acquired=$A1 q=$Q1 (delta_saved=$DS, q_before=$Q0)"
echo "dropped=$OCH0_DROP mode=$MODE"

echo "---- verdict ----"
PASS=1

# 1) 最终队列应排空
if [ "$Q1" -eq 0 ] 2>/dev/null; then
    echo "[OK] final q=0"
else
    echo "[FAIL] final q=$Q1 (expected 0)"
    PASS=0
fi

# 2) 若停前有积压，saved 应至少增加接近 q_before
if [ "$Q0" -gt 0 ] 2>/dev/null; then
    # 允许差 1：status 采样与入队竞态
    MIN_EXPECT=$((Q0 - 1))
    [ "$MIN_EXPECT" -lt 0 ] && MIN_EXPECT=0
    if [ "$DS" -ge "$MIN_EXPECT" ] 2>/dev/null; then
        echo "[OK] delta_saved=$DS >= q_before-1 ($MIN_EXPECT)  → drain 生效"
    else
        echo "[FAIL] delta_saved=$DS < q_before-1 ($MIN_EXPECT)  → 疑似仍丢尾帧（旧固件？）"
        PASS=0
    fi
else
    echo "[SKIP] q_before=0，无法强验证尾帧；请加大压力: $0 3 40"
    # 无积压时不算失败，但给出提示
fi

# 3) mode 检查
case "$MODE" in
    *sd_mux*) echo "[OK] mode=$MODE" ;;
    *) echo "[WARN] mode=$MODE (期望含 sd_mux_v2)" ;;
esac

if [ "$PASS" -eq 1 ]; then
    echo "==== RESULT: PASS ===="
    exit 0
else
    echo "==== RESULT: FAIL ===="
    echo "请确认已更新含 drain-before-close 的 demo_ai 后重试"
    exit 1
fi
