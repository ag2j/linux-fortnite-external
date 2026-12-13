# fortnite-linux-external — build
CXX      ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wno-unused-parameter -Wno-missing-field-initializers
CPPFLAGS += -Iinclude -Ithird_party
LIBS     := -lglfw -lGL -lX11 -lXext -lXi -lXtst -lpthread -ldl

BIN   := fncheat
BUILD := build
IMGUI := third_party/imgui

SRC := src/fncheat.cpp \
       $(IMGUI)/imgui.cpp \
       $(IMGUI)/imgui_draw.cpp \
       $(IMGUI)/imgui_tables.cpp \
       $(IMGUI)/imgui_widgets.cpp \
       $(IMGUI)/imgui_impl_glfw.cpp \
       $(IMGUI)/imgui_impl_opengl3.cpp

OBJ := $(patsubst %.cpp,$(BUILD)/%.o,$(SRC))

all: $(BIN)

$(BIN): $(OBJ)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJ) $(LIBS)

$(BUILD)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD) $(BIN)

.PHONY: all clean
