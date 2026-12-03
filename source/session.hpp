#pragma once
#include "room.hpp"

typedef enum {UNLOGIN, LOGIN} ss_statu;

class session{
    private:
        int _ssid;
        std::string _id;
        ss_statu _statu;
        wsserver_t::timer_ptr _tp;
    public:
        session(int ssid): _ssid(ssid){
            DLOG("SESSION:%d 被创建", _ssid);
        }
        ~session(){
            DLOG("SESSION:%d 被删除", _ssid);
        }
        void set_statu(ss_statu statu) {_statu = statu;}
        void set_timer(const wsserver_t::timer_ptr &tp){_tp=tp;}
        void set_id(const std::string &id){_id=id;}
    public:
        std::string get_id(){return _id;}
        wsserver_t::timer_ptr& get_timer(){return _tp;}
        bool is_login(){return _statu==LOGIN;}
        int ssid(){return _ssid;}
};

#define SESSION_TIMEOUT 30000
#define SESSION_FOREVER -1

using session_ptr = std::shared_ptr<session>;
class session_manager{
    private:
        int _next_ssid;
        std::mutex _mutex;
        std::map<int, session_ptr> _session;
        wsserver_t *_server;
    public:
        session_manager(wsserver_t *srv):_next_ssid(1), _server(srv){
            DLOG("SESSION管理器初始化完毕");
        }
        ~session_manager(){DLOG("SESSION管理器即将销毁");}
    public:
        session_ptr create_session(const std::string &id, ss_statu statu){
            std::unique_lock<std::mutex> lock(_mutex);
            session_ptr ssp(new session(_next_ssid));
            ssp->set_statu(statu);
            ssp->set_id(id);
            _session.insert(std::make_pair(_next_ssid, ssp));
            ++_next_ssid;
            return ssp;
        }
        session_ptr get_session_by_ssid(int ssid){
            std::unique_lock<std::mutex> lock(_mutex);
            auto it = _session.find(ssid);
            if(it == _session.end()){
                return session_ptr();
            }
            return it->second;
        }
        void remove_session(int ssid){
            std::unique_lock<std::mutex> lock(_mutex);
            _session.erase(ssid);
        }
        void append_session(const session_ptr &ssp){
            std::unique_lock<std::mutex> lock(_mutex);
            _session.insert(std::make_pair(ssp->ssid(), ssp));
        }
        void set_session_expire_time(int ssid, int ms){
            //依赖于websocketpp的定时器来完成session生命周期的管理
            //在客户端建立websocket长连接之后，session应该是永久存在的
            //登录之后，创建session，session需要在指定时间无通信后删除
            //进入游戏大厅或者游戏房间，则永久
            //退出游戏房间、游戏大厅则临时
            session_ptr ssp = get_session_by_ssid(ssid);
            if(ssp.get() == nullptr){
                return;
            }
            wsserver_t::timer_ptr tp = ssp->get_timer();
            //1.在session永久存在的情况下， 设置永久存在
            if(tp.get() == nullptr && ms == SESSION_FOREVER){
                return;
            }
            //2.在session永久存在的情况下，设置指定时间之后被删除的定时任务
            if(tp.get() == nullptr && ms != SESSION_FOREVER){
                //理论上，这里的set_timer只能传入一个函数指针，通过bind，可以给这个函数指针带上参数
                wsserver_t::timer_ptr tmp_tp = _server->set_timer(ms, std::bind(&session_manager::remove_session, this, ssid));
                ssp->set_timer(tmp_tp);
            }
            //3.在session设置了定时删除的情况下，设置永久存在
            if(tp.get() != nullptr && ms == SESSION_FOREVER){
                //删除定时任务，但是删除定时任务会导致它直接被执行所以要重新添加一次
                tp->cancel();//取消并不是立即取消的，而是服务器收到这个信息才会取消
                //重新添加一个session信息
                ssp->set_timer(wsserver_t::timer_ptr());
                _server->set_timer(0, std::bind(&session_manager::append_session, this, ssp));
            }
            //4.在session设置了定时删除的情况下，重置删除时间
            if(tp.get() != nullptr && ms != SESSION_FOREVER){
                tp->cancel();//取消并不是立即取消的，而是服务器收到这个信息才会取消
                //重新添加一个session信息
                ssp->set_timer(wsserver_t::timer_ptr());
                _server->set_timer(0, std::bind(&session_manager::append_session, this, ssp));
                wsserver_t::timer_ptr tmp_tp = _server->set_timer(ms, std::bind(&session_manager::remove_session, this, ssid));
                ssp->set_timer(wsserver_t::timer_ptr(tmp_tp));
            }
        }
        void remove_session_by_id(const std::string &id){
            std::unique_lock<std::mutex> lock(_mutex);
            for(auto it = _session.begin(); it != _session.end(); ){
                if(it->second->get_id() == id){
                    wsserver_t::timer_ptr tp = it->second->get_timer();
                    if(tp.get() != nullptr) tp->cancel();   // 先掐定时器，避免它之后又回调一次
                    it = _session.erase(it);
                } 
                else{
                    ++it;
                }
            }
        }
};