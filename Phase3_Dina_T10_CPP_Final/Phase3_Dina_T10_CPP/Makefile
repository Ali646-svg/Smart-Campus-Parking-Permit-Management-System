CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS += -Iinclude
LDLIBS += -lcrypto -pthread
COMMON = src/Models.cpp src/Crypto.cpp src/Repository.cpp src/Common.cpp src/Accounts.cpp src/Permits.cpp src/Gate.cpp src/Enforcement.cpp src/Admin.cpp src/QR.cpp
WEB = src/View.cpp src/Controller.cpp src/HttpServer.cpp
OBJECTS = $(COMMON:%.cpp=build/%.o) $(WEB:%.cpp=build/%.o)
DEPS = $(OBJECTS:.o=.d) build/src/main.d build/tests/acceptance.d
.PHONY: all test clean
all: campuspark
campuspark: $(OBJECTS) build/src/main.o
	$(CXX) $(CXXFLAGS) $^ $(LDLIBS) -o $@
acceptance_tests: $(OBJECTS) build/tests/acceptance.o
	$(CXX) $(CXXFLAGS) $^ $(LDLIBS) -o $@
build/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@
test: acceptance_tests
	./acceptance_tests
clean:
	rm -rf build campuspark acceptance_tests *.o
-include $(DEPS)
