CXX ?= g++
FLAGS := -std=c++17 -O2 -DARDUINO=10819 -w -Ishim -Igfx -I../src
sim: main.cpp gfx/Adafruit_GFX.cpp ../src/*.h ../src/handheld.ino
	$(CXX) $(FLAGS) main.cpp gfx/Adafruit_GFX.cpp -o sim -lz -lm
test: test_light.cpp main.cpp gfx/Adafruit_GFX.cpp ../src/*.h ../src/handheld.ino
	$(CXX) $(FLAGS) test_light.cpp gfx/Adafruit_GFX.cpp -o test-light -lz -lm
	./test-light
clean:
	rm -f sim test-light
.PHONY: test clean
