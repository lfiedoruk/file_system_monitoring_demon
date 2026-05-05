TARGET = file_system_monitoring_daemon
SRC = file_system_monitoring_daemon.c
LIBS = -lssl -lcrypto

all: $(TARGET)

$(TARGET): $(SRC)
	gcc $(SRC) -o $(TARGET) $(LIBS)

clean:
	rm -f *.o $(TARGET)

.PHONY: all clean