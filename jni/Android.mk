LOCAL_PATH := $(call my-dir)

include $(CLEAR_VARS)
LOCAL_MODULE := main

# main.cpp + os arquivos do gerador de mundo do projeto de PSP
GEN := ../psp/src/world/level/levelgen
LOCAL_SRC_FILES := main.cpp stubs.cpp vorbis.c \
    $(addprefix $(GEN)/, ImprovedNoise.cpp PerlinNoise.cpp Synth.cpp biome.cpp caves.cpp \
    mcpegen.cpp features_common.cpp gen_features.cpp \
    feature_cactus.cpp feature_clay.cpp feature_flower.cpp feature_lake.cpp \
    feature_mushroom.cpp feature_ore.cpp feature_reeds.cpp feature_snow.cpp \
    feature_spring.cpp feature_tree_birch.cpp feature_tree_jungle.cpp \
    feature_tree_oak.cpp feature_tree_pine.cpp feature_tree_spruce.cpp)

LOCAL_C_INCLUDES := $(LOCAL_PATH)/../shim $(LOCAL_PATH) $(LOCAL_PATH)/../psp/src
LOCAL_ARM_MODE := arm
LOCAL_CFLAGS := -O3 -ffast-math -funroll-loops -march=armv6 -mfloat-abi=softfp -mfpu=vfp
LOCAL_LDLIBS := -llog -landroid -lEGL -lGLESv1_CM -lOpenSLES
LOCAL_STATIC_LIBRARIES := android_native_app_glue
include $(BUILD_SHARED_LIBRARY)

$(call import-module,android/native_app_glue)
