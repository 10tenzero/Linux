#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <arpa/inet.h>

#define BUFFER_SIZE 1024
#define NAME_SIZE 32

int sockfd;
char name[NAME_SIZE];

// 接收消息线程
void *receive_messages(void *arg) {
    char buffer[BUFFER_SIZE];
    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        int bytes = recv(sockfd, buffer, sizeof(buffer) - 1, 0);
        if (bytes <= 0) {
            printf("\n与服务器断开连接。\n");
            exit(0);
        }
        buffer[bytes] = '\0';
        printf("%s", buffer);
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    struct sockaddr_in server_addr;
    char buffer[BUFFER_SIZE];
    char server_ip[16] = "127.0.0.1";  // 默认IP（本机）
    
    // ========== 新增：支持命令行参数 ==========
    if (argc >= 2) {
        strcpy(server_ip, argv[1]);  // 使用命令行输入的IP
        printf("连接到服务器: %s\n", server_ip);
    } else {
        printf("使用默认服务器: 127.0.0.1 (本机)\n");
        printf("提示: 可以这样指定IP: ./chat_client 192.168.1.100\n");
    }
    // ========================================
    
    printf("======= 聊天室客户端 =======\n");
    printf("请输入用户名: ");
    fgets(name, NAME_SIZE, stdin);
    name[strcspn(name, "\n")] = 0;
    
    // 创建 socket
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        perror("socket");
        exit(1);
    }
    
    // 服务器地址
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(8888);
    server_addr.sin_addr.s_addr = inet_addr(server_ip);  // 使用变量IP
    
    // 连接服务器
    if (connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect");
        printf("\n连接失败！请检查：\n");
        printf("1. 服务器IP是否正确\n");
        printf("2. 服务器是否已启动\n");
        printf("3. 防火墙是否允许8888端口\n");
        exit(1);
    }
    
    // 发送用户名
    send(sockfd, name, strlen(name), 0);
    
    printf("\n连接成功！\n");
    printf("命令说明:\n");
    printf("  /list   - 查看在线用户\n");
    printf("  /quit   - 退出聊天室\n\n");
    
    // 创建接收线程
    pthread_t tid;
    pthread_create(&tid, NULL, receive_messages, NULL);
    
    // 发送消息主循环
    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        fgets(buffer, BUFFER_SIZE, stdin);
        
        if (send(sockfd, buffer, strlen(buffer), 0) < 0) {
            break;
        }
        
        if (strcmp(buffer, "/quit\n") == 0 || strcmp(buffer, "/quit") == 0) {
            printf("退出聊天室。\n");
            break;
        }
    }
    
    close(sockfd);
    return 0;
}
