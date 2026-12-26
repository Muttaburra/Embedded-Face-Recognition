CROSS_COMPILER ?= arm-rockchip830-linux-uclibcgnueabihf-
ledctl: main.cc ledctl.cc ledctl.h
	$(CROSS_COMPILER)g++ -std=c++11 -pthread main.cc ledctl.cc -o $@
.PHONY: clean
clean:
	rm -f ledctl
