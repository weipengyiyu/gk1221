#!/bin/sh
set -eu

# Usage:
#   ./update_app.sh
# Copies deploy files to /mnt/local (does NOT update /etc/init.d/rcS).

DEPLOY_DIR="/mnt/deploy"
NFS_SERVER="192.168.1.250"
NFS_PATH="/home/ps/wp/work/deploy"

echo "---------------- mount SD card to /mnt/sd"
MOUNT_POINT=/mnt/sd

# 0. 先检查 SD 卡是否已经挂载到目标目录
if grep -q " $MOUNT_POINT " /proc/mounts; then
    echo "SD 卡已挂载: $MOUNT_POINT (无需重复挂载)"
else
    echo "SD 卡未挂载, 尝试自动探测并挂载..."
    mkdir -p "$MOUNT_POINT"
    chmod 777 "$MOUNT_POINT" 2>/dev/null || true

    SD_DEV=""

    # 1. 优先寻找带分区的设备
    for d in /dev/mmcblk*p*; do
        [ -b "$d" ] || continue
        SD_DEV="$d"
        break
    done

    # 2. 未找到分区则寻找整盘设备
    if [ -z "$SD_DEV" ]; then
        for d in /dev/mmcblk[0-9]*; do
            [ -b "$d" ] || continue
            case "$d" in
                /dev/mmz_userdev) continue ;;
            esac
            SD_DEV="$d"
            break
        done
    fi

    # 3. 执行挂载逻辑 (加入 async,noatime 高性能参数)
    if [ -z "$SD_DEV" ]; then
        echo "警告: 未找到 SD 卡设备, 跳过挂载"
    else
        echo "找到 SD 卡设备: $SD_DEV"
        if grep -q "^$SD_DEV " /proc/mounts; then
            echo "设备 $SD_DEV 已挂载到其他位置, 跳过挂载"
        else
            echo "正在挂载 $SD_DEV -> $MOUNT_POINT ..."
            if mount -t vfat -o rw,async,noatime,nodiratime,umask=0000 "$SD_DEV" "$MOUNT_POINT"; then
                echo "挂载成功: $SD_DEV -> $MOUNT_POINT"
            else
                echo "警告: 挂载失败 $SD_DEV, 跳过(不影响开机)"
            fi
        fi
    fi
fi

sleep 1

# ----------------------------------------------------------------------
# 确认 SD 卡最终状态, 并初始化 /mnt/sd/jm
# ----------------------------------------------------------------------
if grep -q " $MOUNT_POINT " /proc/mounts; then
    echo "SD 卡已挂载成功"

    if [ ! -d "/mnt/sd/jm" ]; then
        echo "目录 /mnt/sd/jm 不存在, 开始从 /mnt/local 初始化..."
        mkdir -p /mnt/sd/jm

        if [ -d "/mnt/local" ]; then
            echo "拷贝 /mnt/local/ 内容到 /mnt/sd/jm/ (自动跳过 lost+found)"
            for item in /mnt/local/*; do
                [ -e "$item" ] || continue
                case "$item" in
                    */lost+found) continue ;; # 忽略损坏的 lost+found 目录
                esac
                cp -r "$item" /mnt/sd/jm/
            done
            
            echo "正在同步数据到 SD 卡 (sync)..."
            sync
            echo "拷贝完成: /mnt/local 内容已同步到 /mnt/sd/jm"
        else
            echo "警告: /mnt/local 目录不存在, 仅创建空目录 /mnt/sd/jm"
        fi
        
        echo "初始化 /mnt/sd/jm 完成"
    else
        echo "/mnt/sd/jm 目录已存在, 跳过初始化拷贝"
    fi

    LOCAL_DIR="/mnt/sd/jm"
    echo "更新目标目录: $LOCAL_DIR (SD 卡)"
else
    echo "SD 卡未挂载, 将使用 /mnt/local 作为更新目标"
    LOCAL_DIR="/mnt/local"
    echo "更新目标目录: $LOCAL_DIR (本地)"
fi

# ----------------------------------------------------------------------
# 等待用户确认
# ----------------------------------------------------------------------
echo ""
echo "============================================"
echo "  准备工作完成，更新目标目录: $LOCAL_DIR"
echo "  按 Enter 键继续执行更新操作..."
echo "  按 Ctrl+C 取消本次更新"
echo "============================================"
read -r _
echo "用户确认, 开始执行更新..."

LOG_FILE="$DEPLOY_DIR/copy_history.log"
COUNT_FILE="$DEPLOY_DIR/copy_count.txt"

LINE=$(ps -ef | grep '\./demo_ai 32' | grep -v grep || true)

if [ -n "$LINE" ]; then
    TEMP="${LINE#* }"
    PID="${TEMP%% *}"

    if echo "$PID" | grep -qE '^[0-9]+$'; then
        echo "Killing existing demo_ai process (PID: $PID)..."
        kill -9 "$PID" || true
    fi
else
    echo "No matching './demo_ai 32' process found, skipping kill step."
fi

echo "---------------- mount $DEPLOY_DIR"

if [ ! -d "$DEPLOY_DIR" ]; then
    echo "Mount point $DEPLOY_DIR does not exist, creating..."
    mkdir -p "$DEPLOY_DIR"
fi

if ! grep -q " $DEPLOY_DIR " /proc/mounts; then
    echo "Mounting $NFS_SERVER:$NFS_PATH to $DEPLOY_DIR ..."
    mount -t nfs -o nolock "$NFS_SERVER:$NFS_PATH" "$DEPLOY_DIR"
    echo "Mount successful."
else
    echo "Directory $DEPLOY_DIR is already mounted."
fi

if [ ! -d "$LOCAL_DIR" ]; then
    echo "ERROR: Local target directory $LOCAL_DIR does not exist!"
    exit 1
fi

if [ -f "$COUNT_FILE" ]; then
    TOTAL_COPY_COUNT=$(tr -d '[:space:]' < "$COUNT_FILE")

    case "$TOTAL_COPY_COUNT" in
        ''|*[!0-9]*)
            echo "WARNING: Invalid copy count, resetting to 0."
            TOTAL_COPY_COUNT=0
            ;;
    esac
else
    TOTAL_COPY_COUNT=0
    printf '%s\n' "$TOTAL_COPY_COUNT" > "$COUNT_FILE"
fi

if [ ! -f "$LOG_FILE" ]; then
    printf '%s\n' \
        "time | duration_seconds | copy_count | status | source | destination" \
        > "$LOG_FILE"
fi

# 记录本次更新失败的文件数
FAIL_COUNT=0
FAILED_FILES=""

# ----------------------------------------------------------------------
# 核心增强: 带安全校验与临时文件原子覆盖的拷贝函数
# ----------------------------------------------------------------------
copy_file()
{
    SOURCE_FILE="$1"
    TARGET_FILE="$2"

    START_TIME=$(date '+%Y-%m-%d %H:%M:%S %z')
    START_SECONDS=$(date '+%s')

    echo "----------------------------------------"
    echo "Copying $SOURCE_FILE -> $TARGET_FILE"

    # 1. 检查源文件是否存在
    if [ ! -f "$SOURCE_FILE" ]; then
        echo "❌ ERROR: 源文件不存在: $SOURCE_FILE"
        FAIL_COUNT=$((FAIL_COUNT + 1))
        FAILED_FILES="$FAILED_FILES\n  - $SOURCE_FILE (源文件缺失)"
        return 1
    fi

    # 2. 临时文件路径（安全原子写入）
    TEMP_TARGET="${TARGET_FILE}.tmp_update"
    
    # 在此代码块中临时禁用 set -e，防止单文件报错导致整个脚本挂掉
    set +e
    
    # 拷贝到临时文件
    cp "$SOURCE_FILE" "$TEMP_TARGET"
    COPY_RES=$?

    if [ $COPY_RES -eq 0 ]; then
        # 3. 大小大小校验 (比对 bytes)
        SRC_SIZE=$(wc -c < "$SOURCE_FILE" 2>/dev/null | tr -d ' ')
        TGT_SIZE=$(wc -c < "$TEMP_TARGET" 2>/dev/null | tr -d ' ')

        if [ "$SRC_SIZE" -eq "$TGT_SIZE" ]; then
            # 校验成功，原子覆盖原文件
            mv "$TEMP_TARGET" "$TARGET_FILE"
            
            END_SECONDS=$(date '+%s')
            DURATION=$((END_SECONDS - START_SECONDS))
            TOTAL_COPY_COUNT=$((TOTAL_COPY_COUNT + 1))

            TEMP_COUNT_FILE="${COUNT_FILE}.$$"
            printf '%s\n' "$TOTAL_COPY_COUNT" > "$TEMP_COUNT_FILE"
            mv "$TEMP_COUNT_FILE" "$COUNT_FILE"

            printf '%s | %s | %s | SUCCESS | %s | %s\n' \
                "$START_TIME" "$DURATION" "$TOTAL_COPY_COUNT" "$SOURCE_FILE" "$TARGET_FILE" >> "$LOG_FILE"

            echo "✅ Copy success (Size: $SRC_SIZE bytes)."
            set -e
            return 0
        else
            echo "❌ ERROR: 文件校验失败! 源: ${SRC_SIZE}B, 拷贝后: ${TGT_SIZE}B"
            rm -f "$TEMP_TARGET"
            COPY_RES=99
        fi
    fi

    # 如果拷贝或校验失败
    END_SECONDS=$(date '+%s')
    DURATION=$((END_SECONDS - START_SECONDS))
    rm -f "$TEMP_TARGET" 2>/dev/null

    FAIL_COUNT=$((FAIL_COUNT + 1))
    FAILED_FILES="$FAILED_FILES\n  - $SOURCE_FILE"

    printf '%s | %s | %s | FAILED(%s) | %s | %s\n' \
        "$START_TIME" "$DURATION" "$TOTAL_COPY_COUNT" "$COPY_RES" "$SOURCE_FILE" "$TARGET_FILE" >> "$LOG_FILE"

    echo "❌ ERROR: Failed to copy $SOURCE_FILE"
    set -e
    return 0  # 返回 0 避免触发外层的 set -e 退出
}

printf '\n===== Deployment started: %s =====\n' \
    "$(date '+%Y-%m-%d %H:%M:%S %z')" >> "$LOG_FILE"

echo "---------------- move board files from $DEPLOY_DIR to $LOCAL_DIR"

echo "--------------- move version_update.txt"
copy_file "$DEPLOY_DIR/version_update.txt" "$LOCAL_DIR/version_update.txt"

echo "--------------- move demo_ai"
copy_file "$DEPLOY_DIR/demo_ai" "$LOCAL_DIR/demo_ai"

echo "--------------- move start_imx728_adas.sh"
copy_file "$DEPLOY_DIR/start_imx728_adas.sh" "$LOCAL_DIR/start_imx728_adas.sh"
chmod +x "$LOCAL_DIR/start_imx728_adas.sh" 2>/dev/null || true

echo "--------------- move vpss_yuv_record_test.sh"
copy_file "$DEPLOY_DIR/vpss_yuv_record_test.sh" "$LOCAL_DIR/vpss_yuv_record_test.sh"
chmod +x "$LOCAL_DIR/vpss_yuv_record_test.sh" 2>/dev/null || true

echo "--------------- move vpss_yuv_drain_verify.sh"
copy_file "$DEPLOY_DIR/vpss_yuv_drain_verify.sh" "$LOCAL_DIR/vpss_yuv_drain_verify.sh"
chmod +x "$LOCAL_DIR/vpss_yuv_drain_verify.sh" 2>/dev/null || true

echo "--------------- move X3C_imx728_96717_96712_30fps_8m.sh"
copy_file "$DEPLOY_DIR/X3C_imx728_96717_96712_30fps_8m.sh" "$LOCAL_DIR/X3C_imx728_96717_96712_30fps_8m.sh"

echo "--------------- move config_1221.ini"
copy_file "$DEPLOY_DIR/config_1221.ini" "$LOCAL_DIR/config_1221.ini"

echo "--------------- move isp.bin"
mkdir -p "$LOCAL_DIR/lib/jm_config"
copy_file "$DEPLOY_DIR/lib/jm_config/isp.bin" "$LOCAL_DIR/lib/jm_config/isp.bin"

echo "--------------- move model/*"
mkdir -p "$LOCAL_DIR/model"
copy_file "$DEPLOY_DIR/model/gnn_laneline_detect_640x360_rgb888hwc_v0102_20250715.bin" "$LOCAL_DIR/model/gnn_laneline_detect_640x360_rgb888hwc_v0102_20250715.bin"
copy_file "$DEPLOY_DIR/model/gnn_opensource_yolov5_detect_640x640_rgb888hwc_v0101_20250519.bin" "$LOCAL_DIR/model/gnn_opensource_yolov5_detect_640x640_rgb888hwc_v0101_20250519.bin"

echo "--------------- move ark7118.sh"
copy_file "$DEPLOY_DIR/ark7118.sh" "$LOCAL_DIR/ark7118.sh"

echo "--------------- move ark7118_colors.sh"
copy_file "$DEPLOY_DIR/ark7118_colors.sh" "$LOCAL_DIR/ark7118_colors.sh"

echo "--------------- move update_app.sh"
copy_file "$DEPLOY_DIR/update_app.sh" "$LOCAL_DIR/update_app.sh"

echo "----------------------------------------------------"
echo "正在刷盘 (sync)..."
sync

printf '===== Deployment completed: %s, success copies: %s, failures: %s =====\n' \
    "$(date '+%Y-%m-%d %H:%M:%S %z')" \
    "$TOTAL_COPY_COUNT" \
    "$FAIL_COUNT" >> "$LOG_FILE"

echo "===================================================="
if [ "$FAIL_COUNT" -eq 0 ]; then
    echo "🎉 所有文件同步成功！累计同步成功文件数: $TOTAL_COPY_COUNT"
else
    echo "⚠️ 警告: 部分文件同步失败！失败文件总数: $FAIL_COUNT"
    printf "失败文件列表:%b\n" "$FAILED_FILES"
    echo "请检查 NFS 网络或 SD 卡存储空间后重试。"
fi
echo "日志详情见: $LOG_FILE"
echo "===================================================="
