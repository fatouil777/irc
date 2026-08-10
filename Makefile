CXX = c++
CXXFLAGS = -Wall -Wextra -Werror -std=c++98

NAME = ircserv
TEST = parser_test
INCLUDES = -Iinclude
SRCS = main.cpp src/Parser.cpp src/Client.cpp src/Channel.cpp src/Server.cpp
OBJS = $(SRCS:.cpp=.o)

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $@

test: tests/parser_test.cpp src/Parser.cpp include/Parser.hpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) tests/parser_test.cpp src/Parser.cpp -o $(TEST)
	./$(TEST)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS)

fclean: clean
	rm -f $(NAME)

re: fclean all
