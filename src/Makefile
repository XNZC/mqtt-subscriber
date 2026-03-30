CC = gcc
CFLAGS = -Wall -Wextra -g

EXTRA = -lmosquitto -luci -lsqlite3

TARGET=../mqtt-subscriber
LDFLAGS = /usr/lib
BUILD_DIR=../build

SRC = $(wildcard *.c)
OBJ = $(SRC:.c=.o)

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) -L $(LDFLAGS) -o $(TARGET) $(BUILD_DIR)/*.o $(EXTRA)

%.o: %.c
	$(CC) $(CFLAGS) $(INCLUDE_PATHS) -c $< -o $(BUILD_DIR)/$@
