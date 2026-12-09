CXX = g++
WINDRES = windres
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -DUNICODE -D_UNICODE
LDFLAGS = -mwindows -municode -static -static-libgcc -static-libstdc++ -lgdiplus -lwinmm -lcomctl32 -lcomdlg32 -lgdi32 -luser32 -lole32

SRCS = src/main.cpp src/MainWindow.cpp src/SettingsDialog.cpp src/GameConfig.cpp src/AudioEngine.cpp
OBJS = $(SRCS:.cpp=.o) src/resource.res
TARGET = release/BeatKey_WinAPI.exe

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) -o $@ $^ $(LDFLAGS)

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) -c -o $@ $<

src/resource.res: src/resource.rc src/resource.h
	$(WINDRES) -i src/resource.rc -o $@ -O coff

clean:
	del /Q src\*.o src\*.res $(TARGET) 2>nul

.PHONY: all clean
