#pragma once
#include <unordered_map>
#include <map>
#include "db.hpp"
#include "util.hpp"
#include <websocketpp/server.hpp>
#include <websocketpp/config/asio_no_tls.hpp>

typedef websocketpp::server<websocketpp::config::asio> wsserver_t;

class online_manager{
    private:
        std::mutex _mutex;
        std::map<std::string, wsserver_t::connection_ptr> _hall_user;
        std::map<std::string, wsserver_t::connection_ptr> _room_user;
        user_table *_user;
    public:
        online_manager(user_table *user){
            _user = user;
        }
        void enter_game_hall(const std::string &id, wsserver_t::connection_ptr &conn){
            std::unique_lock<std::mutex> lock(_mutex);
            _hall_user.insert(std::make_pair(id, conn));
        }
        void enter_game_room(const std::string &id, wsserver_t::connection_ptr &conn){
            std::unique_lock<std::mutex> lock(_mutex);
            _room_user.insert(std::make_pair(id, conn));
        }
        void exit_game_hall(const std::string &id){
            std::unique_lock<std::mutex> lock(_mutex);
            _hall_user.erase(id);
        }
        void exit_game_room(const std::string &id){
            std::unique_lock<std::mutex> lock(_mutex);
            _room_user.erase(id);
        }
        bool is_in_game_hall(const std::string &id){
            std::unique_lock<std::mutex> lock(_mutex);
            auto it = _hall_user.find(id);
            if(it == _hall_user.end()){
                return false;
            }
            return true;
        }
        bool is_in_game_room(const std::string &id){
            std::unique_lock<std::mutex> lock(_mutex);
            auto it = _room_user.find(id);
            if(it == _room_user.end()){
                return false;
            }
            return true;
        }
        int show_all_hall(const std::string &id, Json::Value *jvp){
            std::unique_lock<std::mutex> lock(_mutex);
            int i=0;
            auto it = _hall_user.begin();
            while(it != _hall_user.end()){
                if(it->first != id){
                    int ret = _user->select_by_id(it->first, jvp[i]);
                    if(ret == 0){
                        ELOG("search error");
                        return 0;
                    }
                    ++i;
                }
                ++it;
            }
            return i;
        }
        int show_all_room(const std::string &id, Json::Value *jvp){
            std::unique_lock<std::mutex> lock(_mutex);
            int i=0;
            auto it = _room_user.begin();
            while(it != _room_user.end()){
                if(it->first != id){
                    int ret = _user->select_by_id(it->first, jvp[i]);
                    if(ret == 0){
                        ELOG("search error");
                        return 0;
                    }
                    ++i;
                }
                ++it;
            }
            return i;
        }
        wsserver_t::connection_ptr get_conn_from_hall(const std::string &id){
            std::unique_lock<std::mutex> lock(_mutex);
            auto it = _hall_user.find(id);
            if(it == _hall_user.end()){
                return wsserver_t::connection_ptr();
            }
            return it->second;
        }
        wsserver_t::connection_ptr get_conn_from_room(const std::string &id){
            std::unique_lock<std::mutex> lock(_mutex);
            auto it = _room_user.find(id);
            if(it == _room_user.end()){
                return wsserver_t::connection_ptr();
            }
            return it->second;
        }
        bool invite(const std::string &id1, const std::string &id2);
        void broadcast_to_hall(const std::string &body){
            for(auto e : _hall_user){
                e.second->send(body);
            }
        }
        std::string get_id_by_conn(const wsserver_t::connection_ptr &conn){
            std::unique_lock<std::mutex> lock(_mutex);
            for(auto &kv : _hall_user) if(kv.second.get() == conn.get()) return kv.first;
            for(auto &kv : _room_user) if(kv.second.get() == conn.get()) return kv.first;
            return "";
        }
};