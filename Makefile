CC = gcc
CFLAGS = -std=c17 -Wall -Wextra -Wunused

SRC = src/main.c 
TARGET = ipk25chat-client

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $(TARGET) $(SRC) 

clean:
	rm -f $(TARGET)

rebuild: clean all