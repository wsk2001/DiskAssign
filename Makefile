# Makefile for nmake (Visual Studio)

# Compiler
CXX = cl.exe

# Compiler flags
# /W4: Warning level 4
# /EHsc: Enable C++ exception handling
# /std:c++17: Use C++17 standard
# /Fe<name>: Set output executable name
# /Fo<name>: Set output object file name
CXXFLAGS = /W4 /EHsc /std:c++17

# Linker flags
LDFLAGS = user32.lib advapi32.lib shell32.lib kernel32.lib

# Target executable
TARGET = DiskAssigner.exe

# Source files
SRCS = DiskAssigner.cpp utils.cpp

# Object files
OBJS = $(SRCS:.cpp=.obj)

# Default target
all: $(TARGET)

# Link target
$(TARGET): $(OBJS)
    $(CXX) $(CXXFLAGS) /Fe$(TARGET) $(OBJS) $(LDFLAGS)

# Compile source files to object files
.cpp.obj:
    $(CXX) $(CXXFLAGS) /c $< /Fo$@

# Clean build artifacts
clean:
    del $(TARGET) $(OBJS) *.ilk *.pdb

# Phony targets
.PHONY: all clean
