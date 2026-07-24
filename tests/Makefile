CXX := c++
CXXFLAGS := -Wall -Wextra -Werror -pedantic -std=c++98
CPPFLAGS := -I../inc

NAME := parser_tests
SOURCES := parser_tests.cpp \
	../srcs/irc-parser.cpp \
	../srcs/irc-buffer-manager.cpp \
	../srcs/irc-protocol.cpp
HEADERS := ../inc/irc-message.hpp \
	../inc/irc-parser.hpp \
	../inc/irc-buffer-manager.hpp \
	../inc/irc-protocol.hpp \
	../inc/command-dispatcher.hpp

.PHONY: all test clean re

all: $(NAME)

$(NAME): $(SOURCES) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) $(SOURCES) -o $(NAME)

test: $(NAME)
	./$(NAME)

clean:
	rm -f $(NAME)

re: clean all
