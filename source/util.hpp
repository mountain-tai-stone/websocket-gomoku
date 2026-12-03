#pragma once
#include "logger.hpp"
#include <mysql/mysql.h>
#include <string>
#include <vector>
#include <jsoncpp/json/json.h>
#include <sstream>
#include <fstream>
#include <memory>

class mysql_util{
    public:
        static MYSQL *mysql_create(const std::string &host, 
            const std::string &username,
            const std::string &password,
            const std::string &dbname,
            uint16_t port = 3333){
            //1.初始化MySQL句柄
            MYSQL *mfp = mysql_init(nullptr);
            if(mfp == nullptr){
                ELOG("mysql_init() error");
                return NULL;
            }
            //2.开启自动重连：MySQL 空闲超过 wait_timeout 后连接会失效，
            //   下一次查询时由客户端自动重建连接，避免长时间运行后所有请求失败。
#if MYSQL_VERSION_ID < 80000
            my_bool reconnect = 1;
#else
            bool reconnect = true;
#endif
            if(mysql_options(mfp, MYSQL_OPT_RECONNECT, &reconnect) != 0){
                ELOG("mysql_options(MYSQL_OPT_RECONNECT) failed: %s", mysql_error(mfp));
            }
            //3.连接服务器
            if(mysql_real_connect(mfp, host.c_str(), username.c_str(), password.c_str(), dbname.c_str(), port, nullptr, 0) == nullptr){
                ELOG("mysql_real_connect() error: %s", mysql_error(mfp));
                mysql_close(mfp);
                return NULL;
            }
            //4.设置客户端字符集
            if (mysql_set_character_set(mfp, "utf8") != 0) {
                ELOG("设置字符集失败: %s", mysql_error(mfp));
                mysql_close(mfp);
                return NULL;
            }
            //5.选择要操作的数据库
            if(mysql_select_db(mfp, dbname.c_str()) != 0){
                ELOG("mysql_select_db() error: %s", mysql_error(mfp));
                mysql_close(mfp);
                return NULL;
            }
            return mfp;
        }

        // 按当前连接字符集转义字符串，供 SQL 拼接使用。
        // 注意：这只能防注入，不能替代预处理语句；生产代码优先使用 mysql_stmt_*。
        static std::string escape(MYSQL *mysql, const std::string &input){
            std::vector<char> buffer(input.size() * 2 + 1);
            unsigned long length = mysql_real_escape_string(
                mysql, &buffer[0], input.c_str(), static_cast<unsigned long>(input.size()));
            return std::string(&buffer[0], length);
        }

        static bool mysql_exec(MYSQL *mysql, const std::string &sql){
            // mysql_ping 在开启自动重连后会尝试恢复已断开的连接。
            if(mysql_ping(mysql) != 0){
                ELOG("mysql_ping() failed: %s", mysql_error(mysql));
                return false;
            }
            int ret = mysql_query(mysql, sql.c_str());
            if(ret != 0){
                ELOG("%s", sql.c_str());
                ELOG("mysql query failed: %s", mysql_error(mysql));
                return false;
            }
            return true;
        }

        static void mysql_destroy(MYSQL *mysql){
            if(mysql != NULL){
                mysql_close(mysql);
            }
            return;
        }
};

class json_util{
    public:
        static bool serialize(const Json::Value &root, std::string &str){
            //2.实例化一个StreamWriterBuilder工厂类对象
            Json::StreamWriterBuilder swb;
            //3.通过StreamWriterBuilder工厂类对象生产一个StreamWriter对象
            std::unique_ptr<Json::StreamWriter> sw(swb.newStreamWriter());
            //4.使用StreamWriter对象，对Json::Value中存储的数据进行序列化
            std::stringstream ss;
            int ret = sw->write(root, &ss);//创建写入流，通过写入流，将Json数据写入创建出来的流中
            if(ret != 0){
                ELOG("write() error");
                return false;
            }
            str = ss.str();
            //DLOG("此处的str为：%s", str.c_str());
            return true;
        }
        static bool unserialize(const std::string &str, Json::Value &root){
            //1.实例化一个CharReaderBuild工厂类对象
            Json::CharReaderBuilder crb;
            //2.使用CharReaderBuilder工厂类生产一个CharReader对象
            std::unique_ptr<Json::CharReader> cr(crb.newCharReader()); 
            //3.定义一个Json::Value对象存储解析后的数据
            std::string err;
            //4.使用CharReader对象进行json格式字符串str的反序列化
            //parse(char *start, char *end, Json::Value *val, string *err)
            bool ret = cr->parse(str.c_str(), str.c_str() + str.size(), &root, &err);
            if(ret == false){
                ELOG("json unserialize failed: %s", err.c_str());
                return false;
            }
            return true;
        }
};

class string_util{
    public:
        static int split(const std::string &src, const std::string &sep, std::vector<std::string> &res){
            size_t pos, idx =0;
            while(idx < src.size()){
                pos = src.find(sep, idx);
                if(pos == std::string::npos){
                    res.push_back(src.substr(idx));
                    break;
                }
                if(pos == idx){
                    idx += sep.size();
                    continue;
                }
                res.push_back(src.substr(idx, pos - idx));
                idx = pos + sep.size();
            }
            return res.size();
        }
};

class file_util{
    public:
        static bool read(const std::string &filename, std::string &body){
            std::ifstream ifs(filename, std::ios::binary);//二进制形式打开文件
            if(ifs.is_open() == false){
                ELOG("%s file open failed!", filename.c_str());
                return false;
            }
            size_t fsize = 0;
            ifs.seekg(0, std::ios::end);
            fsize = ifs.tellg();//拿到文件大小
            ifs.seekg(0, std::ios::beg);
            body.resize(fsize);
            ifs.read(&body[0], fsize);
            if(ifs.good() == false){
                ELOG("read %s file content failed!", filename.c_str());
                ifs.close();
                return false;
            }
            ifs.close();
            return true;
        }
};