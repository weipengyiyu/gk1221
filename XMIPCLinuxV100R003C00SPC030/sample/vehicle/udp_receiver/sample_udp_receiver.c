#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "xmedia_type.h"
#include "sample_comm_private_udp.h"

#define BUFFER_SIZE 4096    // 接收缓冲区大小
#define MAX_RETRIES 5       // 接收失败重试次数

xmedia_s32 check_packet_head(sample_socket_packet_head *head)
{
    if (head->magic != 0x5a5a5a5a) {
        printf("not head \n");
        return XMEDIA_FAILURE;
    }

    return XMEDIA_SUCCESS;
}

xmedia_s32 main(xmedia_s32 argc, xmedia_char *argv[]) {
    if (argc != 4) {
        fprintf(stderr, "Usage: %s <listen_ip> <port> <output_file>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    const xmedia_char *listen_ip = argv[1];
    xmedia_s32 port = atoi(argv[2]);
    const xmedia_char *filename = argv[3];

    // 创建UDP套接字
    xmedia_s32 sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    // 设置地址重用
    xmedia_s32 opt = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
        perror("Setsockopt failed");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    // 绑定到指定地址
    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);

    if (inet_pton(AF_INET, listen_ip, &serv_addr.sin_addr) <= 0) {
        perror("Invalid address");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    if (bind(sockfd, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("Bind failed");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    // 打开输出文件
    FILE *fp = fopen(filename, "wb");
    if (!fp) {
        perror("File open failed");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    printf("Listening on %s:%d\n", listen_ip, port);
    printf("Saving data to: %s\n", filename);

    // 主接收循环
    struct sockaddr_in client_addr;
    socklen_t addr_len = sizeof(client_addr);
    xmedia_char *buffer = malloc(BUFFER_SIZE);
    xmedia_s32 retry_count = 0;
    ssize_t total_bytes = 0;
    sample_socket_packet_head head;
    xmedia_u32 head_len = sizeof(sample_socket_packet_head);

    xmedia_char *pdata = buffer + head_len;

    while (1) {
        ssize_t n = recvfrom(sockfd, buffer, BUFFER_SIZE, 0,
                            (struct sockaddr*)&client_addr, &addr_len);

        if (n < 0) {
            if (++retry_count > MAX_RETRIES) {
                perror("Too many receive errors");
                break;
            }
            continue;
        }

        memcpy((xmedia_char *)&head, buffer, head_len);

        // 重置重试计数器
        retry_count = 0;

        check_packet_head(&head);

        // 写入文件
        size_t written = fwrite(pdata, 1, (n - head_len), fp);
        if (written != (size_t)(n - head_len)) {
            perror("File write error");
            break;
        }

        total_bytes += n;
        printf("\rReceived: %zd bytes", total_bytes);
        fflush(stdout);

        // 立即刷新文件缓冲区
        if (fflush(fp) != 0) {
            perror("File flush error");
            break;
        }
    }

    // 清理资源
    free(buffer);
    fclose(fp);
    close(sockfd);
    printf("\nReceiver shutdown\n");
    return 0;
}
