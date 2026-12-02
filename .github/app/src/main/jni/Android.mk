LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := GBMenu
LOCAL_CPPFLAGS += -std=c++17 -fexceptions -frtti -fvisibility=hidden
LOCAL_C_INCLUDES += $(LOCAL_PATH)
LOCAL_SRC_FILES := Main.cpp
LOCAL_LDLIBS += -llog -ldl
include $(BUILD_SHARED_LIBRARY)
