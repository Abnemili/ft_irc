NAME     = ircserv
CXX      = c++
CXXFLAGS = -Wall -Wextra -Werror -std=c++98

SRCS = main.cpp \
       src/Server.cpp \
       src/Helpers.cpp \
       src/Client.cpp \
       src/Channel.cpp \
       src/Parser.cpp \
       commands/Pass.cpp \
       commands/Nick.cpp \
       commands/User.cpp \
       commands/Join.cpp \
       commands/Part.cpp \
       commands/Privmsg.cpp \
       commands/Kick.cpp \
       commands/Invite.cpp \
       commands/Topic.cpp \
       commands/Mode.cpp \
       commands/Names.cpp \
       commands/Who.cpp \

OBJS = $(SRCS:.cpp=.o)
INCS = -I include

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) $(INCS) -c $< -o $@

clean:
	rm -f $(OBJS)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re