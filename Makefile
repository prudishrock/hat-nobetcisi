CXX ?= g++
CXXFLAGS ?= -std=c++11 -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined

test: build/test_link_monitor
	./$<

build/test_link_monitor: tests/test_link_monitor.cpp hat-nobetcisi/LinkMonitor.cpp hat-nobetcisi/LinkMonitor.h
	@mkdir -p build
	$(CXX) $(CXXFLAGS) -o $@ tests/test_link_monitor.cpp hat-nobetcisi/LinkMonitor.cpp

clean:
	rm -rf build
.PHONY: test clean
