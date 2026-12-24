# WT это папка с Wasmtime C API, внутри include и lib
WT ?= ../build/wasmtime
OUT = ../build/monovm
FLAGS = -std=c++20 -O2 -Wall -Wextra -isystem $(WT)/include
LINK = $(WT)/lib/libwasmtime.so -Wl,-rpath,$(abspath $(WT)/lib) -pthread

all: $(OUT)/demo $(OUT)/check

$(OUT)/%: %.cpp monovm.cpp monovm.h
	mkdir -p $(OUT)
	$(CXX) $(FLAGS) $< monovm.cpp $(LINK) -o $@

check: all
	$(OUT)/check

.PHONY: all check

# Плагин из C: ms сам пишет обёртку и собирает .wasm. Нужны свежий ms и zig (или ZIG=/путь/к/zig)
MS ?= ../ms
plugin: $(OUT)/plugin_check
	$(MS) plugin build example/tools.ms example/tools.c
	$(OUT)/plugin_check example/tools.wasm
.PHONY: plugin
