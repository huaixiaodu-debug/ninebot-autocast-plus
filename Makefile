# ninebotautocast plus — 加固版：可配置 bundle id / 网段 / 周期补拉 / 双通道日志
# 纯 C + CoreFoundation，无注入，root LaunchDaemon
ARCHS = arm64e
TARGET = iphone:clang:latest:14.0
include $(THEOS)/makefiles/common.mk

TOOL_NAME = ninebotautocast
ninebotautocast_FILES = main.c
ninebotautocast_CFLAGS = -Wall -Wno-deprecated-declarations -O2
ninebotautocast_FRAMEWORKS = CoreFoundation
ninebotautocast_CODESIGN_FLAGS = -Sent.plist
ninebotautocast_INSTALL_PATH = /usr/bin

include $(THEOS_MAKE_PATH)/tool.mk

after-stage::
	mkdir -p $(THEOS_STAGING_DIR)/Library/LaunchDaemons
	cp com.ninebot.autocast.plus.plist $(THEOS_STAGING_DIR)/Library/LaunchDaemons/
