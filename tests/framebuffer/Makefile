CROSS_COMPILER ?= arm-rockchip830-linux-uclibcgnueabihf-
fb_test: main.c framebuffer.c framebuffer.h
	$(CROSS_COMPILER)gcc -std=gnu99 main.c framebuffer.c -o $@
.PHONY: clean
clean:
	rm -f fb_test
