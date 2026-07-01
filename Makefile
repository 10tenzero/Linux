CC = gcc
CFLAGS = -Wall -pthread
TARGET_SERVER = chat_server
TARGET_CLIENT = chat_client

all: $(TARGET_SERVER) $(TARGET_CLIENT)

$(TARGET_SERVER): server.c
	$(CC) $(CFLAGS) -o $(TARGET_SERVER) server.c

$(TARGET_CLIENT): client.c
	$(CC) $(CFLAGS) -o $(TARGET_CLIENT) client.c

clean:
	rm -f $(TARGET_SERVER) $(TARGET_CLIENT) chat_history.log

run_server:
	./$(TARGET_SERVER)

run_client:
	./$(TARGET_CLIENT)

.PHONY: all clean run_server run_client
