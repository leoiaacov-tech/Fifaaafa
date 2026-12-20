TARGET = futbol.elf
OBJS = main.o
KOS_CFLAGS += -Wall -O2 -std=gnu11

all: rm-elf $(TARGET)

include $(KOS_BASE)/Makefile.rules

.RECIPEPREFIX = >

clean: rm-elf
> -rm -f $(OBJS)

rm-elf:
> -rm -f $(TARGET)

$(TARGET): $(OBJS)
> kos-cc -o $(TARGET) $(OBJS) -lm
