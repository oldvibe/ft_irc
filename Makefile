CXX= c++
RM= rm -rf
CXX_FLAGS= -Wall -Wextra -Werror --std=c++98

SRC= main.cpp \
	srcs/network-server.cpp \
	srcs/network-serverGS.cpp

OBJ= $(SRC:.cpp=.o)

HEADER= inc/network-server.hpp

NAME= ircserv

all: ${NAME}

${NAME}: ${OBJ}
	${CXX} ${CXX_FLAGS} ${OBJ} -o ${NAME}

%.o: %.cpp ${HEADER}
	${CXX} ${CXX_FLAGS} -c $< -o $@

clean:
	${RM} ${OBJ}

fclean: clean
	${RM} ${NAME}

re: fclean all

.PHONY: all clean fclean re