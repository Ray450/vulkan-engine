# Detect OS
ifeq ($(OS),Windows_NT)

TARGET = main.exe
CC     = gcc
CXX    = g++

VULKAN_SDK ?= C:/VulkanSDK/1.3.280.0
GLSL_COMPILER = "$(VULKAN_SDK)/Bin/glslc.exe"

INCLUDES = -I../../core -I../../external -I../../core/audio -I../../core/graphics -I../../core/platform -I"$(VULKAN_SDK)/Include"
CFLAGS   = -D_USE_MATH_DEFINES -MMD -MP $(INCLUDES)
CXXFLAGS = -std=c++17 -D_USE_MATH_DEFINES -MMD -MP $(INCLUDES)
LIBS     = -L"$(VULKAN_SDK)/Lib" -lvulkan-1 -lgdi32 -luser32 -lpthread -lwinmm

CORE_FOLDER          = ../../core
CORE_MEMORY_FOLDER   = ../../core/memory
MATH_FOLDER          = ../../core/math
GRAPHICS_FOLDER      = ../../core/graphics
VULKAN_FOLDER        = ../../core/graphics/vulkan
VULKAN_MEMORY_FOLDER = ../../core/graphics/vulkan/memory
PRIMITIVES_FOLDER    = ../../core/graphics/primitives
AUDIO_FOLDER         = ../../core/audio
PLATFORM_FOLDER      = ../../core/platform
SHADER_FOLDER        = ../../core/shaders
SHADER_OUT           = ../../core/shaders/compiled

CPP_SRC = main.cpp \
          $(wildcard $(CORE_FOLDER)/*.cpp) \
          $(wildcard $(CORE_MEMORY_FOLDER)/*.cpp) \
          $(wildcard $(MATH_FOLDER)/*.cpp) \
          $(wildcard $(GRAPHICS_FOLDER)/*.cpp) \
          $(wildcard $(VULKAN_FOLDER)/*.cpp) \
          $(wildcard $(VULKAN_MEMORY_FOLDER)/*.cpp) \
          $(wildcard $(PRIMITIVES_FOLDER)/*.cpp) \
          $(wildcard $(AUDIO_FOLDER)/*.cpp)
C_SRC   = $(wildcard $(PLATFORM_FOLDER)/win32/*.c)
OBJS    = $(CPP_SRC:.cpp=.o) $(C_SRC:.c=.o)

GLSL_SHADERS  = $(wildcard $(SHADER_FOLDER)/*.glsl)
COMP_SHADERS  = $(wildcard $(SHADER_FOLDER)/*.comp)
GLSL_VERT_SPV = $(patsubst $(SHADER_FOLDER)/%.glsl,$(SHADER_OUT)/%.vert.spv,$(GLSL_SHADERS))
GLSL_FRAG_SPV = $(patsubst $(SHADER_FOLDER)/%.glsl,$(SHADER_OUT)/%.frag.spv,$(GLSL_SHADERS))
COMP_SPV      = $(patsubst $(SHADER_FOLDER)/%.comp,$(SHADER_OUT)/%.comp.spv,$(COMP_SHADERS))

all: $(TARGET) $(GLSL_VERT_SPV) $(GLSL_FRAG_SPV) $(COMP_SPV)

$(TARGET): $(OBJS)
	$(CXX) $^ -o $@ $(CXXFLAGS) $(LIBS)

%.o: %.cpp
	$(CXX) -c $< -o $@ $(CXXFLAGS)

%.o: %.c
	$(CXX) -c $< -o $@ $(CXXFLAGS)

$(SHADER_OUT)/%.vert.spv: $(SHADER_FOLDER)/%.glsl
	mkdir "$(subst /,\,$(SHADER_OUT))" 2>nul || exit 0
	$(GLSL_COMPILER) -fshader-stage=vert -DVERT $< -o $@

$(SHADER_OUT)/%.frag.spv: $(SHADER_FOLDER)/%.glsl
	mkdir "$(subst /,\,$(SHADER_OUT))" 2>nul || exit 0
	$(GLSL_COMPILER) -fshader-stage=frag -DFRAG $< -o $@

$(SHADER_OUT)/%.comp.spv: $(SHADER_FOLDER)/%.comp
	mkdir "$(subst /,\,$(SHADER_OUT))" 2>nul || exit 0
	$(GLSL_COMPILER) -I$(SHADER_FOLDER) $< -o $@

run:
	./$(TARGET)

-include $(OBJS:.o=.d)

clean:
	del /Q $(TARGET) *.o *.d 2>nul || exit 0
	for /r ..\..\core %%f in (*.o *.d) do @del /Q "%%f" 2>nul
	if exist ..\..\core\shaders\compiled rmdir /S /Q ..\..\core\shaders\compiled

else

TARGET = main
CC     = gcc
CXX    = g++

GLSL_COMPILER = glslc

INCLUDES = -I../../core -I../../external -I../../core/audio -I../../core/graphics -I../../core/platform
ifneq ($(VULKAN_SDK),)
INCLUDES += -I$(VULKAN_SDK)/include
LIBS_VK   = -L$(VULKAN_SDK)/lib -lvulkan
else
LIBS_VK   = -lvulkan
endif

WAYLAND_CFLAGS := $(shell pkg-config --cflags wayland-client wayland-cursor 2>/dev/null)
WAYLAND_LIBS   := $(shell pkg-config --libs wayland-client wayland-cursor 2>/dev/null)

CFLAGS   = -MMD -MP $(INCLUDES) $(WAYLAND_CFLAGS)
CXXFLAGS = -std=c++17 -MMD -MP $(INCLUDES) $(WAYLAND_CFLAGS)
LIBS     = $(LIBS_VK) -ldl -lpthread -lasound -lX11 $(WAYLAND_LIBS) -lm

CORE_FOLDER          = ../../core
CORE_MEMORY_FOLDER   = ../../core/memory
MATH_FOLDER          = ../../core/math
GRAPHICS_FOLDER      = ../../core/graphics
VULKAN_FOLDER        = ../../core/graphics/vulkan
VULKAN_MEMORY_FOLDER = ../../core/graphics/vulkan/memory
PRIMITIVES_FOLDER    = ../../core/graphics/primitives
AUDIO_FOLDER         = ../../core/audio
PLATFORM_FOLDER      = ../../core/platform
SHADER_FOLDER        = ../../core/shaders
SHADER_OUT           = ../../core/shaders/compiled

CPP_SRC = main.cpp \
          $(wildcard $(CORE_FOLDER)/*.cpp) \
          $(wildcard $(CORE_MEMORY_FOLDER)/*.cpp) \
          $(wildcard $(MATH_FOLDER)/*.cpp) \
          $(wildcard $(GRAPHICS_FOLDER)/*.cpp) \
          $(wildcard $(VULKAN_FOLDER)/*.cpp) \
          $(wildcard $(VULKAN_MEMORY_FOLDER)/*.cpp) \
          $(wildcard $(PRIMITIVES_FOLDER)/*.cpp) \
          $(wildcard $(AUDIO_FOLDER)/*.cpp)
C_SRC   = $(wildcard $(PLATFORM_FOLDER)/linux/*.c)
OBJS    = $(CPP_SRC:.cpp=.o) $(C_SRC:.c=.o)

GLSL_SHADERS  = $(wildcard $(SHADER_FOLDER)/*.glsl)
COMP_SHADERS  = $(wildcard $(SHADER_FOLDER)/*.comp)
GLSL_VERT_SPV = $(patsubst $(SHADER_FOLDER)/%.glsl,$(SHADER_OUT)/%.vert.spv,$(GLSL_SHADERS))
GLSL_FRAG_SPV = $(patsubst $(SHADER_FOLDER)/%.glsl,$(SHADER_OUT)/%.frag.spv,$(GLSL_SHADERS))
COMP_SPV      = $(patsubst $(SHADER_FOLDER)/%.comp,$(SHADER_OUT)/%.comp.spv,$(COMP_SHADERS))

all: $(TARGET) $(GLSL_VERT_SPV) $(GLSL_FRAG_SPV) $(COMP_SPV)

$(TARGET): $(OBJS)
	$(CXX) $^ -o $@ $(CXXFLAGS) $(LIBS)

%.o: %.cpp
	$(CXX) -c $< -o $@ $(CXXFLAGS)

%.o: %.c
	$(CXX) -c $< -o $@ $(CXXFLAGS)

$(SHADER_OUT)/%.vert.spv: $(SHADER_FOLDER)/%.glsl
	mkdir -p $(SHADER_OUT)
	$(GLSL_COMPILER) -fshader-stage=vert -DVERT $< -o $@

$(SHADER_OUT)/%.frag.spv: $(SHADER_FOLDER)/%.glsl
	mkdir -p $(SHADER_OUT)
	$(GLSL_COMPILER) -fshader-stage=frag -DFRAG $< -o $@

$(SHADER_OUT)/%.comp.spv: $(SHADER_FOLDER)/%.comp
	mkdir -p $(SHADER_OUT)
	$(GLSL_COMPILER) -I$(SHADER_FOLDER) $< -o $@

run:
	./$(TARGET)

-include $(OBJS:.o=.d)

clean:
	rm -f $(OBJS) $(OBJS:.o=.d) $(TARGET)
	rm -rf $(SHADER_OUT)

endif

ifeq ($(DEBUG),1)
CFLAGS   += -DDEBUG -g
CXXFLAGS += -DDEBUG -g
endif
