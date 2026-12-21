CC       = gcc
CXX      = g++
CFLAGS   = -Wall -Wextra -Wpedantic -std=c11 -Iinclude
CXXFLAGS = -Wall -Wextra -Wpedantic -std=c++17 -Iinclude -Igoogletest/googletest/include -Igoogletest/googletest
LDFLAGS  = -static -static-libgcc -static-libstdc++ -pthread

APP      = weather_app.exe
GUI_BIN  = weather_gui.exe
TEST_BIN = run_tests.exe

LIB_SRCS   = src/validation.c src/weather_record.c src/file_handler.c src/report.c src/live_weather.c
LIB_OBJS   = $(LIB_SRCS:.c=.o)
MAIN_OBJ   = src/main.o
GUI_SRCS   = src/gui_main.c src/india_cartography.c src/india_terrain_tex.c src/shp_map.c $(LIB_SRCS)
TEST_OBJ   = tests/test_weather.o
GTEST_SRCS = googletest/googletest/src/gtest-all.cc googletest/googletest/src/gtest_main.cc

.PHONY: all gui run test clean

all: $(APP)

$(APP): $(LIB_OBJS) $(MAIN_OBJ)
	$(CC) $(CFLAGS) -o $@ $^ -lwinhttp

gui: $(GUI_BIN)
	./$(GUI_BIN)

$(GUI_BIN): $(GUI_SRCS)
	$(CC) $(CFLAGS) -o $@ $^ -luser32 -lgdi32 -lwinhttp -lcomdlg32 -lm -mwindows

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

tests/test_weather.o: tests/test_weather.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

test: $(LIB_OBJS) $(TEST_OBJ)
	$(CXX) $(CXXFLAGS) -o $(TEST_BIN) $(LIB_OBJS) $(TEST_OBJ) $(GTEST_SRCS) $(LDFLAGS) -lwinhttp
	./$(TEST_BIN)

run: $(APP)
	./$(APP)

clean:
	powershell -NoProfile -Command "Get-ChildItem -Path src,tests -Filter *.o -ErrorAction SilentlyContinue | Remove-Item -Force; Remove-Item -Force -ErrorAction SilentlyContinue '$(APP)','$(GUI_BIN)','$(TEST_BIN)','data\imd_report.txt'; exit 0"