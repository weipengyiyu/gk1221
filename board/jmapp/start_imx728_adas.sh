#!/bin/sh
set -eu

echo "---------------- mount SD card to /mnt/sd"
# 自动探测 SD 卡分区并以 umask=0000 (777) 挂载到 /mnt/sd
# 注意: SD 卡仅用于录像, 挂载失败不能中断开机流程(demo_ai 等仍需启动), 故此处不 exit
MOUNT_POINT=/mnt/sd
mkdir -p "$MOUNT_POINT"
chmod 777 "$MOUNT_POINT"

SD_DEV=""

# 1. 优先从 /proc/mounts 中查找已经挂载到目标目录的设备
SD_DEV=$(awk -v mp="$MOUNT_POINT" '$2 == mp {print $1; exit}' /proc/mounts)

# 2. 如果未挂载，则按优先级自动探测物理设备
if [ -z "$SD_DEV" ]; then
    # 优先寻找带分区的设备 (如 mmcblk1p1)
    for d in /dev/mmcblk*p*; do
        [ -b "$d" ] || continue
        SD_DEV="$d"
        break
    done
    
    # 如果没找到分区，再退而寻找整盘设备 (如 mmcblk1)，并排除 mmz_userdev
    if [ -z "$SD_DEV" ]; then
        for d in /dev/mmcblk[0-9]*; do
            [ -b "$d" ] || continue
            # 严格过滤掉 mmz_userdev 以及其他非 mmcblk 开头的设备
            case "$d" in
                /dev/mmz_userdev) continue ;;
            esac
            SD_DEV="$d"
            break
        done
    fi
fi

# 3. 执行挂载逻辑
if [ -z "$SD_DEV" ]; then
    echo "警告: 未找到 SD 卡设备, 跳过挂载"
else
    echo "找到 SD 卡设备: $SD_DEV"
    
    # 已挂载则先卸载, 避免重复挂载
    if grep -q " $MOUNT_POINT " /proc/mounts; then
        umount "$MOUNT_POINT" 2>/dev/null
    fi
    
    # 尝试挂载 (vfat 格式, 开放读写权限)
    if mount -t vfat -o rw,umask=0000 "$SD_DEV" "$MOUNT_POINT"; then
        echo "挂载成功: $SD_DEV -> $MOUNT_POINT (umask=0000)"
        mount | grep "$MOUNT_POINT"
    else
        echo "警告: 挂载失败 $SD_DEV, 跳过(不影响开机)"
    fi
fi

sleep 1

# 根据 SD 卡挂载结果选择加载目录: 优先使用 SD 卡 /mnt/sd/jm, 否则回退到原有路径 /mnt/local
if [ -d "/mnt/sd/jm" ]; then
    CUR_DIR="/mnt/sd/jm"
    echo "找到 SD 卡中的 jm 目录, 从 $CUR_DIR 加载"
else
    CUR_DIR="/mnt/local"
    echo "未找到 SD 卡中的 jm 目录, 使用原有路径: $CUR_DIR"
fi

echo "------$CUR_DIR----------load ko"
cd "$CUR_DIR/lib/ko" || exit 1
./load xm1221v105 -i || exit 1
sleep 3

echo "------$CUR_DIR----------load serdes"
sh $CUR_DIR/X3C_imx728_96717_96712_30fps_8m.sh || exit 1

echo "------$CUR_DIR----------load ark7118"
sh $CUR_DIR/ark7118.sh || exit 1

echo "------$CUR_DIR----------load demo_ai"
sleep 3
cd "$CUR_DIR" || exit 1
./demo_ai 32 1 &
#./demo_ai 32 0 &
DEMO_PID=$!
if [ $? -ne 0 ]; then
        echo "Failed to start demo_ai"
        exit 1
fi
sleep 3

echo "----------------load isp.bin"
cd "$CUR_DIR/lib/jm_config" && ./pq_bin 1 1 0 0 0 0 0 isp.bin || {
        kill $DEMO_PID 2>/dev/null
        exit 1
}

sleep 1
echo "----------------load StartControl"
cd "$CUR_DIR/lib/pq_board_2/arm-gcc12.2.0-linux" && ./StartControl.sh || {
        kill $DEMO_PID 2>/dev/null
        exit 1
}
