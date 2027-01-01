# Alternative to build.bat: mingw32-make [all|test|clean]
CC = gcc
CXX = g++
CFLAGS = -O2 -Wall -Wextra
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra
LDFLAGS = -static

INSTRUMENTATION = build/c_instrumentation.o
ENGINE = $(INSTRUMENTATION) \
	$(patsubst src/mutators/%.c,build/c_%.o,$(wildcard src/mutators/*.c)) \
	$(patsubst src/engine/%.cpp,build/cpp_%.o,$(wildcard src/engine/*.cpp)) \
	$(patsubst src/ui/%.cpp,build/cpp_%.o,$(wildcard src/ui/*.cpp))
HEADERS = $(wildcard src/*/*.h)
PROGRAMS = fuzzer_engine.exe gui_app.exe example_target.exe auto_target.exe

all: $(PROGRAMS)

build/stamp:
	powershell -NoProfile -Command "New-Item -Force -ItemType Directory build | Out-Null; New-Item -Force build/stamp | Out-Null"

build/c_%.o: src/instrumentation/%.c $(HEADERS) | build/stamp
	$(CC) $(CFLAGS) -c $< -o $@

build/c_%.o: src/mutators/%.c $(HEADERS) | build/stamp
	$(CC) $(CFLAGS) -c $< -o $@

build/cpp_%.o: src/engine/%.cpp $(HEADERS) | build/stamp
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/cpp_%.o: src/ui/%.cpp $(HEADERS) | build/stamp
	$(CXX) $(CXXFLAGS) -c $< -o $@

fuzzer_engine.exe: src/main.cpp $(ENGINE)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^

gui_app.exe: src/main_gui.cpp $(ENGINE)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -mwindows -o $@ $^ -lcomctl32 -lcomdlg32 -lole32

example_target.exe: example_target.c $(INSTRUMENTATION)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

auto_target.exe: examples/auto_target.c $(INSTRUMENTATION)
	$(CC) $(CFLAGS) -fsanitize-coverage=trace-pc $(LDFLAGS) -o $@ $^

build/unit_tests.exe: tests/unit_tests.cpp $(ENGINE)
	$(CXX) $(CXXFLAGS) $(LDFLAGS) -o $@ $^

build/test_target.exe: tests/test_target.c | build/stamp
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<

test: all build/unit_tests.exe build/test_target.exe
	build/unit_tests.exe
	powershell -NoProfile -ExecutionPolicy Bypass -File tests/integration.ps1

clean:
	powershell -NoProfile -Command "Remove-Item -Recurse -Force -ErrorAction SilentlyContinue build,fuzzer_engine.exe,gui_app.exe,example_target.exe,auto_target.exe; exit 0"

.PHONY: all test clean
