#!/bin/sh
###
 # @Author: weipeng weipeng@awarevision.cn
 # @Date: 2026-06-02 19:32:18
 # @LastEditors: weipeng weipeng@awarevision.cn
 # @LastEditTime: 2026-06-10 11:25:17
 # @FilePath: /wp/work/gk1221/XMIPCLinuxV100R003C00SPC030/build/update_rcs.sh
 # @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
### 
# update_rcs.sh

# 检查是否传入了 rcS 文件路径参数
if [ -z "$1" ]; then
    echo "错误: 请提供 rcS 文件的路径！"
    exit 1
fi

RCS_FILE="$1"

# 使用 cat 和 heredoc 将内容追加到 rcS 文件中
cat << 'EOF' >> "$RCS_FILE"

set -u

CUR_DIR="/mnt/local"

sleep 4
echo "----------------set eth0 123"
ifconfig eth0 192.168.1.123 up
sleep 1
route add default gw 192.168.1.12

sleep 1
telnetd &

sh "$CUR_DIR/start_imx728_adas.sh"

exit 0


EOF
echo "已成功将启动脚本追加到 $RCS_FILE"
