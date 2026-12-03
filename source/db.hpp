#pragma once
#include "util.hpp"
#include <assert.h>
#include <mutex>


class user_table{
    private:
        MYSQL *_mysql;
        std::mutex _mutex;
    public:
        user_table(const std::string &host, 
            const std::string &username,
            const std::string &password,
            const std::string &dbname,
            uint16_t port = 3333){
            _mysql = mysql_util::mysql_create(host, username, password, dbname, port);
            assert(_mysql != NULL);
        }
        ~user_table(){
            mysql_util::mysql_destroy(_mysql);
            _mysql = NULL;
        }
        bool insert(Json::Value &user){//注册
            #define INSERT_USER "insert into user values('%s', password('%s'), 0, 0)"
            
            if(user["id"].isNull() || user["password"].isNull()){
                DLOG("input is not enough");
                return false;
            }

            Json::Value tmp_js;
            bool ret = select_by_id(user["id"].asCString(), tmp_js);
            if(ret == 1){
                DLOG("user: %s is already exists", user["id"].asCString());
                return false;
            }

            std::string safe_id = mysql_util::escape(_mysql, user["id"].asString());
            std::string safe_password = mysql_util::escape(_mysql, user["password"].asString());
            char sql[4096] = {0};
            snprintf(sql, sizeof(sql), INSERT_USER, safe_id.c_str(), safe_password.c_str());
            {
                std::unique_lock<std::mutex> lock(_mutex);
                ret = mysql_util::mysql_exec(_mysql, sql);
            }
            if(ret == false){
                DLOG("insert user into failed!");
                return false;
            }
            return true;
        }
        bool login(Json::Value &user){//登录
            #define LOGIN_USER "select id, total_count, win_count from user where id = '%s' and password('%s') = password"
            std::string safe_id = mysql_util::escape(_mysql, user["id"].asString());
            std::string safe_password = mysql_util::escape(_mysql, user["password"].asString());
            char sql[4096] = {0};
            int ret;
            snprintf(sql, sizeof(sql), LOGIN_USER, safe_id.c_str(), safe_password.c_str());
            {
                std::unique_lock<std::mutex> lock(_mutex);
                ret = mysql_util::mysql_exec(_mysql, sql);
                if(ret == false){
                    DLOG("user login failed!");
                    return false;
                }
                MYSQL_RES *res = mysql_store_result(_mysql);
                if(res == NULL){
                    DLOG("have no login info!");
                    return false;
                }
                int row_num = mysql_num_rows(res);
                if(row_num != 1){
                    DLOG("have too many users");
                    mysql_free_result(res);
                    return false;
                }
                MYSQL_ROW row = mysql_fetch_row(res);
                user["id"] = row[0];
                user["total_count"] = std::stoi(row[1]);
                user["win_count"] = std::stoi(row[2]);
                mysql_free_result(res);
            }
            return true;
        }
        bool select_by_id(const std::string &id, Json::Value &user){//通过id获取信息
            #define USER_BY_NAME "select id, total_count, win_count from user where id = '%s'"
            std::string safe_id = mysql_util::escape(_mysql, id);
            char sql[4096] = {0};
            int ret;
            snprintf(sql, sizeof(sql), USER_BY_NAME, safe_id.c_str());
            {
                std::unique_lock<std::mutex> lock(_mutex);
                ret = mysql_util::mysql_exec(_mysql, sql);
                if(ret == false){
                    DLOG("search failed!");
                    return false;
                }
                MYSQL_RES *res = mysql_store_result(_mysql);
                if(res == NULL){
                    DLOG("have no info!");
                    return false;
                }
                int row_num = mysql_num_rows(res);
                if(row_num > 1){
                    DLOG("have too many users");
                    DLOG("%d", row_num);
                    mysql_free_result(res);
                    return false;
                }
                else if(row_num == 0){
                    mysql_free_result(res);
                    return false;
                }
                MYSQL_ROW row = mysql_fetch_row(res);
                user["id"] = row[0];
                user["total_count"] = std::stoi(row[1]);
                user["win_count"] = std::stoi(row[2]);
                mysql_free_result(res);
            }
            return true;
        }
        bool win(const std::string &id){//对战场次增加，胜利场次增加
            #define USER_WIN "update user set total_count=total_count + 1, win_count = win_count + 1 where id = '%s'"
            std::string safe_id = mysql_util::escape(_mysql, id);
            char sql[4096] = {0};
            snprintf(sql, sizeof(sql), USER_WIN, safe_id.c_str());
            int ret;
            {
                std::unique_lock<std::mutex> lock(_mutex);
                ret = mysql_util::mysql_exec(_mysql, sql);
            }
            if(ret == false){
                DLOG("win failed!");
                return false;
            }
            return true;
        }
        bool lose(const std::string &id){//对战场次增加
            #define USER_LOSE "update user set total_count=total_count + 1 where id = '%s'"
            std::string safe_id = mysql_util::escape(_mysql, id);
            char sql[4096] = {0};
            snprintf(sql, sizeof(sql), USER_LOSE, safe_id.c_str());
            int ret;
            {
                std::unique_lock<std::mutex> lock(_mutex);
                ret = mysql_util::mysql_exec(_mysql, sql);
            }
            if(ret == false){
                DLOG("lose failed!");
                return false;
            }
            return true;
        }
};