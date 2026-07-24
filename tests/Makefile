CXX := c++
CXXFLAGS := -Wall -Wextra -Werror -pedantic -std=c++98
CPPFLAGS := -I.. -I../inc

NAMES := parser_tests integration_tests

PARSER_SOURCES := parser_tests.cpp \
	../srcs/irc-parser.cpp \
	../srcs/irc-buffer-manager.cpp \
	../srcs/irc-protocol.cpp

INTEGRATION_SOURCES := integration_tests.cpp \
	../Client.cpp \
	../Channel.cpp \
	../Commands.cpp \
	../Replies.cpp \
	../CommandExecutor.cpp \
	../srcs/irc-parser.cpp \
	../srcs/irc-buffer-manager.cpp \
	../srcs/irc-protocol.cpp

PARSER_HEADERS := ../inc/irc-message.hpp \
	../inc/irc-parser.hpp \
	../inc/irc-buffer-manager.hpp \
	../inc/irc-protocol.hpp \
	../inc/command-dispatcher.hpp

INTEGRATION_HEADERS := $(PARSER_HEADERS) \
	../ClientOutput.hpp \
	../Client.hpp \
	../Channel.hpp \
	../Commands.hpp \
	../Replies.hpp \
	../CommandExecutor.hpp

.PHONY: all test clean re

all: $(NAMES)

parser_tests: $(PARSER_SOURCES) $(PARSER_HEADERS)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(PARSER_SOURCES) -o $@

integration_tests: $(INTEGRATION_SOURCES) $(INTEGRATION_HEADERS)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(INTEGRATION_SOURCES) -o $@

test: $(NAMES)
	./parser_tests
	./integration_tests

clean:
	rm -f $(NAMES)

re: clean all
