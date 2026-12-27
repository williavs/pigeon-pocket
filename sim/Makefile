CXX ?= g++
FLAGS := -std=c++17 -O2 -DARDUINO=10819 -w -Ishim -Igfx -I../src
sim: main.cpp gfx/Adafruit_GFX.cpp ../src/*.h ../src/handheld.ino
	$(CXX) $(FLAGS) main.cpp gfx/Adafruit_GFX.cpp -o sim -lz -lm
clean:
	rm -f sim
