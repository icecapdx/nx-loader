CXX := g++
CXXFLAGS := -std=c++17 -Wall -O2
LDFLAGS := -lusb-1.0

SRC := src/main.cpp src/usb/usb.cpp src/transfer/transfer.cpp src/rcm/rcm.cpp
OBJ := $(SRC:.cpp=.o)
BIN := nx-loader

all: $(BIN)

$(BIN): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJ) $(BIN)

install: $(BIN)
	install -Dm755 $(BIN) /usr/local/bin/$(BIN)

uninstall:
	rm -f /usr/local/bin/$(BIN)

.PHONY: all clean install uninstall