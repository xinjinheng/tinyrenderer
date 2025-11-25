# Makefile for TinyRenderer

CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -Werror -O2
LDFLAGS = -pthread

SOURCES = main.cpp our_gl.cpp model.cpp tgaimage.cpp error_handling.cpp
HEADERS = main.h our_gl.h model.h tgaimage.h geometry.h error_handling.h
OBJECTS = $(SOURCES:.cpp=.o)

TARGET = tinyrenderer

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(OBJECTS) -o $(TARGET) $(LDFLAGS)

%.o: %.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) $(TARGET) tinyrenderer.log framebuffer.tga

.PHONY: all clean
