#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <arpa/inet.h>
#include <time.h>

#define PORT 8888
#define MAX_CLIENTS 100
#define BUFFER_SIZE 1024
#define NAME_SIZE 32

// 客户端结构体
typedef struct {
    int sockfd;
    char name[NAME_SIZE];
    int active;
} Client;

Client clients[MAX_CLIENTS];
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
int client_count = 0;

// 获取当前时间字符串
void get_time_str(char *buffer, int size) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    strftime(buffer, size, "%H:%M:%S", tm_info);
}

// 广播消息给所有客户端（除了发送者）
void broadcast(char *message, int sender_sockfd) {
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active && clients[i].sockfd != sender_sockfd) {
            send(clients[i].sockfd, message, strlen(message), 0);
        }
    }
    pthread_mutex_unlock(&mutex);
}

// 保存聊天记录到文件
void save_chat_history(char *message) {
    FILE *fp = fopen("chat_history.log", "a");
    if (fp != NULL) {
        char time_str[20];
        get_time_str(time_str, sizeof(time_str));
        fprintf(fp, "[%s] %s\n", time_str, message);
        fclose(fp);
    }
}

// 发送在线用户列表
void send_user_list(int sockfd) {
    char list_msg[BUFFER_SIZE] = "\n=== 在线用户列表 ===\n";
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active) {
            char line[100];
            snprintf(line, sizeof(line), "  - %s\n", clients[i].name);
            // 检查缓冲区溢出
            if (strlen(list_msg) + strlen(line) < BUFFER_SIZE - 1) {
                strcat(list_msg, line);
            }
        }
    }
    strcat(list_msg, "==================\n");
    pthread_mutex_unlock(&mutex);
    send(sockfd, list_msg, strlen(list_msg), 0);
}

// 处理客户端
void *handle_client(void *arg) {
    int client_sockfd = *(int *)arg;
    char buffer[BUFFER_SIZE];
    char name[NAME_SIZE];
    int client_index = -1;

    // 接收用户名
    recv(client_sockfd, name, sizeof(name), 0);
    name[strcspn(name, "\n")] = 0;

    // 注册客户端
    pthread_mutex_lock(&mutex);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!clients[i].active) {
            clients[i].sockfd = client_sockfd;
            strcpy(clients[i].name, name);
            clients[i].active = 1;
            client_index = i;
            client_count++;
            break;
        }
    }
    pthread_mutex_unlock(&mutex);

    // 发送欢迎消息
    char welcome[BUFFER_SIZE];
    snprintf(welcome, sizeof(welcome), "系统: 欢迎 %s 加入聊天室！\n", name);
    printf("%s", welcome);
    save_chat_history(welcome);
    broadcast(welcome, client_sockfd);
    
    send_user_list(client_sockfd);

    // 接收并转发消息
    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        int bytes = recv(client_sockfd, buffer, sizeof(buffer) - 1, 0);
        
        if (bytes <= 0) {
            // 客户端断开
            char leave_msg[BUFFER_SIZE];
            snprintf(leave_msg, sizeof(leave_msg), "系统: %s 离开了聊天室。\n", name);
            printf("%s", leave_msg);
            save_chat_history(leave_msg);
            broadcast(leave_msg, client_sockfd);
            break;
        }
        
        buffer[bytes] = '\0';
        
        // 处理特殊命令
        if (strcmp(buffer, "/list\n") == 0 || strcmp(buffer, "/list") == 0) {
            send_user_list(client_sockfd);
            continue;
        }
        
        if (strcmp(buffer, "/quit\n") == 0 || strcmp(buffer, "/quit") == 0) {
            break;
        }
        
        // 普通消息 - 优化snprintf防止截断警告
        char msg[BUFFER_SIZE + NAME_SIZE + 5];  // 增大缓冲区
        snprintf(msg, sizeof(msg), "%s: %s", name, buffer);
        printf("%s", msg);
        save_chat_history(msg);
        broadcast(msg, client_sockfd);
    }
    
    // 注销客户端
    pthread_mutex_lock(&mutex);
    clients[client_index].active = 0;
    client_count--;
    close(client_sockfd);
    pthread_mutex_unlock(&mutex);
    
    return NULL;
}

int main() {
    int server_sockfd, client_sockfd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t addr_len = sizeof(client_addr);
    
    // 初始化客户端数组
    memset(clients, 0, sizeof(clients));
    
    // 创建 socket
    server_sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sockfd < 0) {
        perror("socket");
        exit(1);
    }
    
    // 设置端口复用
    int opt = 1;
    setsockopt(server_sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    // 绑定地址
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);
    
    if (bind(server_sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        exit(1);
    }
    
    // 监听
    if (listen(server_sockfd, MAX_CLIENTS) < 0) {
        perror("listen");
        exit(1);
    }
    
    printf("======= 聊天室服务器启动 =======\n");
    printf("端口: %d\n", PORT);
    printf("聊天记录保存位置: chat_history.log\n");
    printf("================================\n\n");
    
    // 接受客户端连接
    while (1) {
        client_sockfd = accept(server_sockfd, (struct sockaddr *)&client_addr, &addr_len);
        if (client_sockfd < 0) {
            perror("accept");
            continue;
        }
        
        printf("新连接: %s:%d\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
        
        pthread_t tid;
        pthread_create(&tid, NULL, handle_client, &client_sockfd);
        pthread_detach(tid);
    }
    
    close(server_sockfd);
    return 0;
}
