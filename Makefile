CC		:= cc
CXX		:= g++
CFLAGS	:= -I. -g
CXXFLAGS:= -I. -g -std=c++17
LDLIBS	:= -lm -lpthread

CXX_SOURCES	:= $(wildcard *.cpp)
C_SOURCES	:= termbox2_impl.c
OBJS	:= $(CXX_SOURCES:.cpp=.o) $(C_SOURCES:.c=.o)
TARGET	:= wv

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJS) $(LDLIBS)

$(OBJS): $(wildcard *.h)

install:
	cp $(TARGET) /usr/local/sbin/

clean:
	rm -f *.o $(TARGET)

.PHONY: all install clean
