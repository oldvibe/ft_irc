NAME := ircserv

CXX := c++
CXXFLAGS := -Wall -Wextra -Werror -pedantic -std=c++98
CPPFLAGS := -I. -Iinc
RM := rm -f

SOURCES := main.cpp \
	Client.cpp \
	Channel.cpp \
	Commands.cpp \
	Replies.cpp \
	CommandExecutor.cpp \
	srcs/irc-parser.cpp \
	srcs/irc-buffer-manager.cpp \
	srcs/irc-protocol.cpp \
	srcs/network-server.cpp \
	srcs/network-serverGS.cpp

OBJECTS := $(SOURCES:.cpp=.o)
HEADERS := $(wildcard *.hpp inc/*.hpp)

.PHONY: all clean fclean re test

all: $(NAME)

$(NAME): $(OBJECTS)
	$(CXX) $(CXXFLAGS) $(OBJECTS) -o $@

%.o: %.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) $(CPPFLAGS) -c $< -o $@

test:
	$(MAKE) -C tests test

clean:
	$(RM) $(OBJECTS)
	$(MAKE) -C tests clean

fclean: clean
	$(RM) $(NAME)

re: fclean all
