CXX := c++
CXXFLAGS := -Wall -Wextra -Werror -pedantic -std=c++98
CPPFLAGS := -I.. -I../inc

NAMES := parser_tests integration_tests network_compat_tests

PARSER_SOURCES := parser_tests.cpp \
	../srcs/irc-parser.cpp \
	../srcs/irc-buffer-manager.cpp \
	../srcs/irc-protocol.cpp

INTEGRATION_SOURCES := integration_tests.cpp \
	../srcs/Client.cpp \
	../srcs/Channel.cpp \
	../srcs/Commands.cpp \
	../srcs/Replies.cpp \
	../srcs/CommandExecutor.cpp \
	../srcs/irc-parser.cpp \
	../srcs/irc-buffer-manager.cpp \
	../srcs/irc-protocol.cpp

NETWORK_COMPAT_SOURCES := network_compat_tests.cpp \
	../srcs/Client.cpp \
	../srcs/Channel.cpp \
	../srcs/Commands.cpp \
	../srcs/Replies.cpp \
	../srcs/CommandExecutor.cpp \
	../srcs/irc-parser.cpp \
	../srcs/irc-buffer-manager.cpp \
	../srcs/irc-protocol.cpp \
	../srcs/network-server.cpp \
	../srcs/network-serverGS.cpp

PARSER_HEADERS := ../inc/irc-message.hpp \
	../inc/irc-parser.hpp \
	../inc/irc-buffer-manager.hpp \
	../inc/irc-protocol.hpp \
	../inc/command-dispatcher.hpp

INTEGRATION_HEADERS := $(PARSER_HEADERS) \
	../inc/ClientOutput.hpp \
	../inc/Client.hpp \
	../inc/Channel.hpp \
	../inc/Commands.hpp \
	../inc/Replies.hpp \
	../inc/CommandExecutor.hpp

NETWORK_COMPAT_HEADERS := $(INTEGRATION_HEADERS) \
	../inc/network-server.hpp

.PHONY: all test clean re

all: $(NAMES)

parser_tests: $(PARSER_SOURCES) $(PARSER_HEADERS)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(PARSER_SOURCES) -o $@

integration_tests: $(INTEGRATION_SOURCES) $(INTEGRATION_HEADERS)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(INTEGRATION_SOURCES) -o $@

network_compat_tests: $(NETWORK_COMPAT_SOURCES) $(NETWORK_COMPAT_HEADERS)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(NETWORK_COMPAT_SOURCES) -o $@

test: $(NAMES)
	./parser_tests
	./integration_tests
	./network_compat_tests

clean:
	rm -f $(NAMES)

re: clean all
