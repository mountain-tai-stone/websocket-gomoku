#include "logger.hpp"
#include "util.hpp"
#include "db.hpp"
#include "online.hpp"
#include "room.hpp"
#include "session.hpp"
#include "hall.hpp"
#include "server.hpp"

#include <cstdlib>
#include <string>

static std::string env_or(const char *key, const char *fallback) {
    const char *value = std::getenv(key);
    return (value != nullptr && *value != '\0') ? std::string(value) : std::string(fallback);
}

int main() {
    // 数据库连接参数全部来自环境变量，避免把地址和口令写进源码。
    const std::string host   = env_or("GOBANG_DB_HOST", "127.0.0.1");
    const std::string user   = env_or("GOBANG_DB_USER", "gobang");
    const std::string pass   = env_or("GOBANG_DB_PASS", "");
    const std::string dbname = env_or("GOBANG_DB_NAME", "gobang");
    const int         port   = std::atoi(env_or("GOBANG_DB_PORT", "3306").c_str());
    const int         listen = std::atoi(env_or("GOBANG_PORT", "8888").c_str());

    setbuf(stdout, NULL);
    gobang_server server(host, user, pass, dbname, static_cast<uint16_t>(port));
    server.start(listen);
    return 0;
}
