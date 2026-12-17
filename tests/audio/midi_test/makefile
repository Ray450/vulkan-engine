# Detect OS
ifeq ($(OS),Windows_NT)

TARGET = main.exe
CXX    = g++

INCLUDES = -I../../../core -I../../../external -I../../../core/audio -I../../../core/platform
CXXFLAGS = -std=c++17 -D_USE_MATH_DEFINES -MMD -MP $(INCLUDES)
LIBS     = -lwinmm

CORE_FOLDER        = ../../../core
CORE_MEMORY_FOLDER = ../../../core/memory
AUDIO_FOLDER       = ../../../core/audio
PLATFORM_FOLDER    = ../../../core/platform

CPP_SRC = main.cpp \
          $(wildcard $(AUDIO_FOLDER)/*.cpp) \
          $(wildcard $(CORE_FOLDER)/*.cpp) \
          $(wildcard $(CORE_MEMORY_FOLDER)/*.cpp) \
          $(wildcard $(PLATFORM_FOLDER)/*.cpp)
OBJS    = $(CPP_SRC:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $^ -o $@ $(CXXFLAGS) $(LIBS)

%.o: %.cpp
	$(CXX) -c $< -o $@ $(CXXFLAGS)

run: all
	./$(TARGET)

-include $(OBJS:.o=.d)

clean:
	del /Q $(TARGET) *.o *.d 2>nul || exit 0
	for /r ..\..\..\core %%f in (*.o *.d) do @del /Q "%%f" 2>nul

else

TARGET = main
CXX    = g++

INCLUDES = -I../../../core -I../../../external -I../../../core/audio -I../../../core/platform
CXXFLAGS = -std=c++17 -MMD -MP $(INCLUDES)
LIBS     = -ldl -lpthread -lasound -lm

CORE_FOLDER        = ../../../core
CORE_MEMORY_FOLDER = ../../../core/memory
AUDIO_FOLDER       = ../../../core/audio
PLATFORM_FOLDER    = ../../../core/platform

CPP_SRC = main.cpp \
          $(wildcard $(AUDIO_FOLDER)/*.cpp) \
          $(wildcard $(CORE_FOLDER)/*.cpp) \
          $(wildcard $(CORE_MEMORY_FOLDER)/*.cpp) \
          $(wildcard $(PLATFORM_FOLDER)/*.cpp)
OBJS    = $(CPP_SRC:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $^ -o $@ $(CXXFLAGS) $(LIBS)

%.o: %.cpp
	$(CXX) -c $< -o $@ $(CXXFLAGS)

run: all
	./$(TARGET)

-include $(OBJS:.o=.d)

clean:
	rm -f $(OBJS) $(OBJS:.o=.d) $(TARGET)

endif

ifeq ($(DEBUG),1)
CXXFLAGS += -DDEBUG -g
endif
