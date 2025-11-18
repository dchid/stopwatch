CC      := gcc
CFLAGS  := -O2 -Wall -Wextra
TARGET  := sw
SRC     := stopwatch.c

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(TARGET)

