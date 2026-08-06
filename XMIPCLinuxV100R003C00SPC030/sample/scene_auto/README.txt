1、使用 sdk\sample\pq_bin 中的编译的程序pq_bin导入 sdk\sample\scene_auto 目录下的sensor图像效果bin文件
2、根据bin 文件命名，比如 xxx_linear_isp_vpss.bin，无mcf模块时，需要屏蔽掉 mcf enable
     eg:导入os08a20_linear_isp_vpss.bin
     cd  sdk/sample/pq_bin
     ./pq_bin 1 1 0 0 0 0 0  ../scene_auto/os08a20/os08a20_linear_isp_vpss.bin
3、导出调试图像效果bin文件时使用pqtool工具界面上的导出按钮或者使用pq_bin程序执行导出均可
4、MCF融合bin导入的方法：
     a、pq tool工具导入：isp、vpss、mcf都要进行勾选，根据软件设置rgb对应vipipe0&mcfichn0，然后导入xxx_rgb_isp_vpss_mcf_vxx.bin即可；
             mono对应vipipe1&mcfichn1，然后导入xxx_mono_isp_vpss_mcf_vxx.bin即可；
     b、pq bin脚本导入：执行 ./pq_bin 1 1 1 0 0 0 0  xxx_rgb_isp_vpss_mcf_vxx.bin导入rgb的参数；
            执行 ./pq_bin 1 1 1 1 0 0 1  xxx_mono_isp_vpss_mcf_vxx.bin导入mono的参数即可。
5、拼接bin导入的方法：
     a、pq tool工具导入：isp、vpss进行勾选，mcf不用勾选，根据软件设置master对应vipipe0，然后导入xxx_stitch_isp_vpss_master.bin即可；
             slave对应vipipe1，然后导入xxx_stitch_isp_vpss_slave.bin即可；
     b、pq bin脚本导入：执行 ./pq_bin 1 1 0 0 0 0 0  xxx_stitch_isp_vpss_master.bin导入vipipe0的参数；
            执行 ./pq_bin 1 1 0 1 0 0 0  xxx_stitch_isp_vpss_slave.bin导入vipipe1的参数即可。
