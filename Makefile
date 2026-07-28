NAME := ircserv

CXX := c++
CXXFLAGS := -Wall -Wextra -Werror -pedantic -std=c++98
CPPFLAGS := -I. -Iinc
RM := rm -f

SOURCES := main.cpp \
	srcs/Client.cpp \
	srcs/Channel.cpp \
	srcs/Commands.cpp \
	srcs/Replies.cpp \
	srcs/CommandExecutor.cpp \
	srcs/irc-parser.cpp \
	srcs/irc-buffer-manager.cpp \
	srcs/irc-protocol.cpp \
	srcs/network-server.cpp \
	srcs/network-serverGS.cpp

OBJECTS := $(SOURCES:.cpp=.o)
HEADERS := inc/Client.hpp \
	inc/Channel.hpp \
	inc/Commands.hpp \
	inc/Replies.hpp \
	inc/CommandExecutor.hpp \
	inc/irc-parser.hpp \
	inc/irc-buffer-manager.hpp \
	inc/irc-protocol.hpp \
	inc/network-server.hpp \
	inc/network-serverGS.hpp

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
