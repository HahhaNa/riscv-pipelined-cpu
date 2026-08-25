# Builds both emulators and runs them back to back on benchmark.txt,
# so the two reported durations can be compared directly.
all: build run

build:
	@mkdir -p obj
	@g++ -o obj/emulator_baseline  emulator_baseline.cpp  -g -std=c++11
	@g++ -o obj/emulator_optimized emulator_optimized.cpp -g -std=c++11

run:
	@./obj/emulator_baseline  benchmark.txt
	@./obj/emulator_optimized benchmark.txt

clean:
	rm -rf obj
