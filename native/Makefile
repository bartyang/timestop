# GameTimer Pro 네이티브 빌드 (MinGW-w64)
#   Linux 교차 컴파일:  make
#   Windows(MSYS2):     make CROSS=
#   단위 테스트(Linux): make test
#   강제 종료 대신 로그만 남기는 시험 빌드: make DRYRUN=1

CROSS   ?= x86_64-w64-mingw32-
CXX      = $(CROSS)g++
CC       = $(CROSS)gcc
WINDRES  = $(CROSS)windres

CXXFLAGS = -std=c++17 -O2 -Os -Wall -Wno-missing-field-initializers -DUNICODE -D_UNICODE \
           -DWINVER=0x0A00 -D_WIN32_WINNT=0x0A00 -D__USE_MINGW_ANSI_STDIO=0 -DNOMINMAX -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti
CFLAGS   = -std=c99 -Os -ffunction-sections -fdata-sections
LDFLAGS  = -municode -mwindows -static -s -Wl,--gc-sections
LIBS     = -lcomctl32 -lshell32 -lole32 -luuid -ladvapi32 -lbcrypt -lnetapi32 -lwtsapi32 -luserenv -lgdi32 -luser32

ifdef DRYRUN
CXXFLAGS += -DGT_DRYRUN
endif

OUT  = build
SRCS = src/main.cpp src/service.cpp src/agent.cpp src/ui.cpp src/ipc.cpp src/winutil.cpp \
       src/crypto.cpp src/policy.cpp src/serialize.cpp
OBJS = $(SRCS:src/%.cpp=$(OUT)/%.o) $(OUT)/qrcodegen.o $(OUT)/app_res.o

all: $(OUT)/GameTimer.exe

$(OUT):
	mkdir -p $(OUT)

$(OUT)/%.o: src/%.cpp src/*.h | $(OUT)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OUT)/qrcodegen.o: third_party/qrcodegen/qrcodegen.c | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/app_res.o: res/app.rc res/app.manifest res/app.ico src/resource.h | $(OUT)
	$(WINDRES) -c 65001 res/app.rc -O coff -o $@

$(OUT)/GameTimer.exe: $(OBJS)
	$(CXX) -o $@ $(OBJS) $(LDFLAGS) $(LIBS)
	@ls -l $@

# Windows API를 쓰지 않는 핵심 로직(정책/직렬화) 테스트 - Linux 기본 g++
test: $(OUT)
	g++ -std=c++17 -O1 -Wall -o $(OUT)/test_core tests/test_core.cpp src/policy.cpp src/serialize.cpp
	./$(OUT)/test_core

# 암호/OTP 테스트 - Windows 실행파일 (Linux에서는 wine으로 실행)
test-win: $(OUT)
	$(CXX) $(CXXFLAGS) -municode -static -o $(OUT)/test_crypto.exe tests/test_crypto.cpp src/crypto.cpp -lbcrypt

clean:
	rm -rf $(OUT)

.PHONY: all clean test test-win
