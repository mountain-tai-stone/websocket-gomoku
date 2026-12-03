CXX ?= g++
CXXFLAGS ?= -std=c++11 -O2 -Wall -Wextra -pthread
MYSQL_CONFIG ?= mysql_config

# mysql_config 在 Debian/Ubuntu 的 libmysqlclient-dev、CentOS 的 mysql-devel 中提供。
# 如果环境里没有它，回退到直接链接 libmysqlclient。
MYSQL_CFLAGS := $(shell $(MYSQL_CONFIG) --cflags 2>/dev/null)
MYSQL_LIBS   := $(shell $(MYSQL_CONFIG) --libs 2>/dev/null || echo -lmysqlclient)

LDLIBS ?= $(MYSQL_LIBS) -lboost_system -ljsoncpp -pthread

.PHONY: all clean

all: gobang

gobang: gobang.cpp logger.hpp util.hpp db.hpp online.hpp room.hpp session.hpp hall.hpp server.hpp
	$(CXX) $(CXXFLAGS) $(MYSQL_CFLAGS) -o $@ gobang.cpp $(LDLIBS)

clean:
	rm -f gobang
