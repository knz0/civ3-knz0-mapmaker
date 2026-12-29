# The program for Windows, made on Linux or Windows with MinGW-w64: make
# The maps and saves checked against tests/maps.txt, on this computer: make test
CROSS ?= x86_64-w64-mingw32-
# -ffp-contract=off: maps have to come out the same whatever the compiler makes of the arithmetic
CXXFLAGS = -std=c++17 -O2 -ffp-contract=off -Wall -Wextra -Wno-missing-field-initializers -Ithird_party/imgui -MMD -MP
CORE = num facts world land scripts snake horror rivers starts resources wonders make save
APP = $(CORE) json settings files draw worker app platform_win main font
GUI = imgui imgui_draw imgui_tables imgui_widgets imgui_impl_dx9 imgui_impl_win32
WIN = $(APP:%=out/win/%.o) $(GUI:%=out/win/%.o) out/win/icon.o
HOST = $(CORE:%=out/host/%.o) out/host/maps.o

out/civ3-map-maker.exe: $(WIN)
	$(CROSS)g++ -static -mwindows -s $(WIN) -o $@ -ld3d9 -ldwmapi -lgdi32 -limm32 -lole32 -luuid -ladvapi32 -lshell32

out/win/%.o: src/%.cpp | out/win
	$(CROSS)g++ $(CXXFLAGS) -c $< -o $@
out/win/%.o: third_party/imgui/%.cpp | out/win
	$(CROSS)g++ $(CXXFLAGS) -w -c $< -o $@
out/win/icon.o: icon.rc icon.ico app.manifest | out/win
	$(CROSS)windres $< -o $@

out/maps: $(HOST)
	$(CXX) $(HOST) -o $@
out/host/%.o: src/%.cpp | out/host
	$(CXX) $(CXXFLAGS) -c $< -o $@
out/host/%.o: tests/%.cpp | out/host
	$(CXX) $(CXXFLAGS) -c $< -o $@
test: out/maps
	./out/maps --check < tests/maps.txt

out/win out/host:
	mkdir -p $@
.PHONY: test
-include $(wildcard out/*/*.d)
