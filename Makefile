BUILD_DIR = Build
RECOG_TARGET = face_recog
REGISTER_TARGET = face_register
TIMESET_TARGET = timeset
LIBC_TYPE ?= uclibc

ifeq ($(LIBC_TYPE),uclibc)
CROSS_COMPILER ?= arm-rockchip830-linux-uclibcgnueabihf-
FREETYPE_ARCH = arm-rockchip830-linux-uclibcgnueabihf
JPEG_ARCH = armhf_uclibc
else ifeq ($(LIBC_TYPE),glibc)
CROSS_COMPILER ?= $(GLIBC_COMPILER)
FREETYPE_ARCH = arm-rockchip830-linux-gnueabihf
JPEG_ARCH = armhf
else
$(error LIBC_TYPE must be uclibc or glibc)
endif

ifeq ($(strip $(CROSS_COMPILER)),)
$(error Please set CROSS_COMPILER or GLIBC_COMPILER)
endif

CC  = $(CROSS_COMPILER)gcc
CXX = $(CROSS_COMPILER)g++


# 两个进程共用的源码
COMMON_SRCS += src/common/app_paths.cc
COMMON_SRCS += src/common/interrupt_signal.cc
COMMON_SRCS += src/common/utf8_text.cc
COMMON_SRCS += src/npu/rknn_model.cpp
COMMON_SRCS += src/npu/rknn_tensor_reader.cpp
COMMON_SRCS += src/face/face_align.cc
COMMON_SRCS += src/face/face_embedding.cc
COMMON_SRCS += src/face/face_model.cc
COMMON_SRCS += src/database/face_database.cc
COMMON_SRCS += src/camera/v4l2_capture.cc
COMMON_SRCS += src/framebuffer/framebuffer.cc
COMMON_SRCS += src/ui/face_ui.cc
COMMON_SRCS += src/ui/freetype_text_renderer.cc
COMMON_SRCS += src/audio/madplayer.cpp
COMMON_SRCS += src/audio/audio_notifier.cc

# 人脸识别进程源码
RECOG_SRCS += src/face_recog_main.cc
RECOG_SRCS += src/app/recognition_app.cc
RECOG_SRCS += src/common/system_time_sync.cc
RECOG_SRCS += src/audio/recognition_audio_policy.cc
RECOG_SRCS += src/face/face_detector_thread.cc
RECOG_SRCS += src/face/face_matcher.cc
RECOG_SRCS += src/face/face_tracker.cc

# 人脸注册进程源码
REGISTER_SRCS += src/face_register_main.cc
REGISTER_SRCS += src/app/registration_app.cc

# 时间设置工具源码
TIMESET_SRCS += src/timeset_main.c


# 编译参数
INCS += -I ./include
INCS += -I ./include/rknn
INCS += -I ./src
INCS += -I ./third_party/freetype/include/freetype2

CFLAGS += $(INCS)
CFLAGS += -Wall
CFLAGS += -std=c99

CXXFLAGS += $(INCS)
CXXFLAGS += -Wall
CXXFLAGS += -std=c++11
CXXFLAGS += -O2 -g
CXXFLAGS += -DRV1106_1103


# 链接参数
LDFLAGS += -L ./lib/$(LIBC_TYPE)
LDFLAGS += -L ./lib/$(LIBC_TYPE)/lib
LDFLAGS += -L ./third_party/freetype/lib/$(FREETYPE_ARCH)
LDFLAGS += -Wl,-rpath,'$$ORIGIN/../lib'

LDFLAGS += -Wl,--start-group
LDFLAGS += -lopencv_features2d
LDFLAGS += -lopencv_highgui
LDFLAGS += -lopencv_imgproc
LDFLAGS += -lopencv_photo
LDFLAGS += -lopencv_video
LDFLAGS += -lopencv_core
LDFLAGS += -lrknnmrt
LDFLAGS += -lfreetype
LDFLAGS += ./third_party/jpeg_turbo/$(JPEG_ARCH)/libturbojpeg.a
LDFLAGS += -Wl,--end-group

LDFLAGS += -lpthread
LDFLAGS += -lm
LDFLAGS += -ldl
LDFLAGS += -lrt

ifeq ($(LIBC_TYPE),glibc)
LDFLAGS += -lfunc_none
endif

TIMESET_LIBS += -lrt

DEPFLAGS = -MMD -MP


# 公共源码对应的目标文件
COMMON_CC_OBJS := \
	$(addprefix $(BUILD_DIR)/, $(notdir $(patsubst %.cc, %.o, $(filter %.cc, $(COMMON_SRCS)))))
COMMON_CXX_OBJS := \
	$(addprefix $(BUILD_DIR)/, $(notdir $(patsubst %.cpp, %.o, $(filter %.cpp, $(COMMON_SRCS)))))

# 识别进程对应的目标文件
RECOG_CC_OBJS := \
	$(addprefix $(BUILD_DIR)/, $(notdir $(patsubst %.cc, %.o, $(filter %.cc, $(RECOG_SRCS)))))
RECOG_CXX_OBJS := \
	$(addprefix $(BUILD_DIR)/, $(notdir $(patsubst %.cpp, %.o, $(filter %.cpp, $(RECOG_SRCS)))))

# 注册进程对应的目标文件
REGISTER_CC_OBJS := \
	$(addprefix $(BUILD_DIR)/, $(notdir $(patsubst %.cc, %.o, $(filter %.cc, $(REGISTER_SRCS)))))
REGISTER_CXX_OBJS := \
	$(addprefix $(BUILD_DIR)/, $(notdir $(patsubst %.cpp, %.o, $(filter %.cpp, $(REGISTER_SRCS)))))

# 时间设置工具对应的目标文件
TIMESET_C_OBJS := \
	$(addprefix $(BUILD_DIR)/, $(notdir $(patsubst %.c, %.o, $(filter %.c, $(TIMESET_SRCS)))))

COMMON_OBJS := $(COMMON_CC_OBJS) $(COMMON_CXX_OBJS)
RECOG_OBJS := $(COMMON_OBJS) $(RECOG_CC_OBJS) $(RECOG_CXX_OBJS)
REGISTER_OBJS := $(COMMON_OBJS) $(REGISTER_CC_OBJS) $(REGISTER_CXX_OBJS)
TIMESET_OBJS := $(TIMESET_C_OBJS)

DEPS += $(COMMON_OBJS:.o=.d)
DEPS += $(RECOG_CC_OBJS:.o=.d) $(RECOG_CXX_OBJS:.o=.d)
DEPS += $(REGISTER_CC_OBJS:.o=.d) $(REGISTER_CXX_OBJS:.o=.d)
DEPS += $(TIMESET_C_OBJS:.o=.d)

ALL_SRCS := $(COMMON_SRCS) $(RECOG_SRCS) $(REGISTER_SRCS) $(TIMESET_SRCS)

vpath %.c $(sort $(dir $(filter %.c, $(ALL_SRCS))))
vpath %.cc $(sort $(dir $(filter %.cc, $(ALL_SRCS))))
vpath %.cpp $(sort $(dir $(filter %.cpp, $(ALL_SRCS))))


.PHONY: all recog register clean install test
all: recog register $(TIMESET_TARGET)
recog: $(RECOG_TARGET)
register: $(REGISTER_TARGET)


$(RECOG_TARGET): $(RECOG_OBJS)
	$(CXX) $^ -o $@ $(LDFLAGS)

$(REGISTER_TARGET): $(REGISTER_OBJS)
	$(CXX) $^ -o $@ $(LDFLAGS)

$(TIMESET_TARGET): $(TIMESET_OBJS)
	$(CC) $^ -o $@ $(TIMESET_LIBS)

$(BUILD_DIR)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) -c $< -o $@ $(CFLAGS) $(DEPFLAGS)

$(BUILD_DIR)/%.o: %.cc
	@mkdir -p $(dir $@)
	$(CXX) -c $< -o $@ $(CXXFLAGS) $(DEPFLAGS)

$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) -c $< -o $@ $(CXXFLAGS) $(DEPFLAGS)


# 安装运行文件
install: $(RECOG_TARGET) $(REGISTER_TARGET) $(TIMESET_TARGET)
	mkdir -p install/bin install/model install/lib install/audio install/font
	cp $(RECOG_TARGET) $(REGISTER_TARGET) $(TIMESET_TARGET) install/bin/
	cp model/RetinaFace.rknn model/mobilefacenet.rknn install/model/
	cp font/simsun_cn.ttc install/font/
	rm -f install/audio/*.mp3
	cp audio/capture_ready.mp3 audio/capture_success.mp3 install/audio/
	-cp audio/target_illegal.mp3 install/audio/
	cp audio/greeting_morning.mp3 audio/greeting_afternoon.mp3 \
		audio/greeting_evening.mp3 install/audio/
	-cp lib/$(LIBC_TYPE)/librknnmrt.so install/lib/
ifeq ($(LIBC_TYPE),glibc)
	cp lib/glibc/libfunc_none.so install/lib/
endif

# 清理构建文件
clean:
	rm -rf $(BUILD_DIR)
	rm -f $(RECOG_TARGET) $(REGISTER_TARGET) $(TIMESET_TARGET) rknn_facedetect
	rm -f install/bin/$(RECOG_TARGET) install/bin/$(REGISTER_TARGET) install/bin/$(TIMESET_TARGET)
	rm -f install/bin/rknn_facedetect

# 测试变量内容
test:
	@echo $(COMMON_SRCS)
	@echo $(RECOG_SRCS)
	@echo $(REGISTER_SRCS)
	@echo $(RECOG_OBJS)
	@echo $(REGISTER_OBJS)
	@echo $(TIMESET_OBJS)

-include $(DEPS)
