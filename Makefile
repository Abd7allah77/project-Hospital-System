CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2
TARGET = hospital

all: $(TARGET)

$(TARGET): hospital.c
	$(CC) $(CFLAGS) hospital.c -o $(TARGET)

install: $(TARGET)
	install -m 755 $(TARGET) /usr/local/bin/$(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: all install clean
