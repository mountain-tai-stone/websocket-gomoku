#pragma once
#include "session.hpp"
#include <vector>

#define INVITE_TIME 10000

class hall_manager{
    private:
        std::mutex _mutex;
        user_table *_tb_user;
        online_manager *_online_user;
        room_manager *_rm;
        wsserver_t *_server;
        std::map<std::string, int> _hall;
        //关于状态的设计，0为空闲，1为邀请中，2为被邀请中，3为对战中
    public:
        hall_manager(user_table *tb_user, online_manager *online_user, room_manager *rm, wsserver_t *srv):
            _tb_user(tb_user), _online_user(online_user), _rm(rm), _server(srv){
                DLOG("大厅管理模块初始化完毕");
            }
        ~hall_manager(){
            DLOG("大厅管理模块即将销毁");
        }
    public:
        void reset_by_id(const std::string &id){
            Json::Value resp;
            std::string body;
            resp["optype"] = "change";
            resp["id"] = id;
            resp["status"] = 0;
            json_util::serialize(resp, body);
            _hall[id] = 0;
            _online_user->broadcast_to_hall(body);
        }
        int check_status_by_id(const std::string &id){
            if(_hall.find(id) == _hall.end()) return -1;
            return _hall[id];
        }
        void into_hall(const std::string &id){
            std::unique_lock<std::mutex> lock(_mutex);
            //广播自己的上线信息给所有在大厅的用户
            
            _hall[id] = 0;
            wsserver_t::connection_ptr conn  = _online_user->get_conn_from_room(id);
            std::string body;
            Json::Value resp;
            bool ret = _tb_user->select_by_id(id, resp);
            if(ret == false){
                DLOG("按照id:%s，查找用户失败", id.c_str());
                return;
            }
            resp["optype"] = "change";
            resp["status"] = _hall[id];
            json_util::serialize(resp, body);
            _online_user->broadcast_to_hall(body);
        }
        void handle_invite(Json::Value &req){
            std::string id1 = req["id1"].asString();
            std::string id2 = req["id2"].asString();
            //id1广播即可，锁死自己的状态，直到对方同意或拒绝
            Json::Value resp1;
            std::string body1;
            resp1["optype"] = "change";
            resp1["id"] = id1;
            resp1["status"] = 1;
            json_util::serialize(resp1, body1);
            _hall[id1] = 1;
            _online_user->broadcast_to_hall(body1);
            //让id2弹出或者什么地方出现一个同意或拒绝的方框即可
            Json::Value resp2;
            std::string body2;
            resp2["optype"] = "change";
            resp2["id"] = id2;
            resp2["status"] = 2;
            resp2["who"] = id1;
            json_util::serialize(resp2, body2);
            _hall[id2] = 2;
            _online_user->broadcast_to_hall(body2);
        }
        void handle_cancel(Json::Value &req){
            std::string id1 = req["id1"].asString();
            std::string id2 = req["id2"].asString();
            //id1广播0
            Json::Value resp1;
            std::string body1;
            resp1["optype"] = "change";
            resp1["id"] = id1;
            resp1["status"] = 0;
            json_util::serialize(resp1, body1);
            _hall[id1] = 0;
            _online_user->broadcast_to_hall(body1);
            if(_hall.find(id2) == _hall.end()) return;
            //让id2广播0
            Json::Value resp2;
            std::string body2;
            resp2["optype"] = "change";
            resp2["id"] = id2;
            resp2["status"] = 0;
            json_util::serialize(resp2, body2);
            _hall[id2] = 0;
            _online_user->broadcast_to_hall(body2);
        }

        void handle_agree(Json::Value &req){
            std::string id1 = req["id1"].asString();
            std::string id2 = req["id2"].asString();
            //id1状态为3
            Json::Value resp1;
            std::string body1;
            resp1["optype"] = "change";
            resp1["id"] = id1;
            resp1["status"] = 3;
            json_util::serialize(resp1, body1);
            _hall[id1] = 3;
            _online_user->broadcast_to_hall(body1);
            //让id2状态为3
            Json::Value resp2;
            std::string body2;
            resp2["optype"] = "change";
            resp2["id"] = id2;
            resp2["status"] = 3;
            json_util::serialize(resp2, body2);
            _hall[id2] = 3;
            _online_user->broadcast_to_hall(body2);

            //一定要先创建房间，再让两个用户的数据进入房间，因为创建房间会校验用户是否在大厅中
            room_ptr rp = _rm->create_room(id2, id1);
            //接着在om里让id1和id2的数据进入房间
            wsserver_t::connection_ptr conn1 = _online_user->get_conn_from_hall(id1);
            wsserver_t::connection_ptr conn2 = _online_user->get_conn_from_hall(id2);
            if(conn1.get() != nullptr) _online_user->enter_game_room(id1, conn1);
            else DLOG("大厅玩家连接异常");
            if(conn2.get() != nullptr) _online_user->enter_game_room(id2, conn2);
            else DLOG("大厅玩家连接异常");
            //id1和id2退出大厅
            _online_user->exit_game_hall(id1);
            _online_user->exit_game_hall(id2);

            //理论上id1和id2两个用户应该退出自己大厅的长连接，创建新的游戏大厅长连接再记录进om的房间map的，但是后续再实现吧
            //这里我们选择直接复用之前的长连接，无需断连了
            
            //发送切换页面的通知，要前端申请game.html
            Json::Value resp3;
            std::string body3;
            resp3["optype"] = "into_game";
            resp3["room_id"] = rp->id();
            resp3["_player_count"] = 2;
            resp3["white"] = rp->white();
            resp3["black"] = rp->black();
            json_util::serialize(resp3, body3);
            if(conn1.get() != nullptr){
                conn1->send(body3);
            }
            if(conn2.get() != nullptr){
                conn2->send(body3);
            }
        }
        void handle_disagree(Json::Value &req){
            std::string id1 = req["id1"].asString();
            std::string id2 = req["id2"].asString();
            //id1状态回到0，不需要弹窗
            Json::Value resp1;
            std::string body1;
            resp1["optype"] = "change";
            resp1["id"] = id1;
            resp1["status"] = 0;
            json_util::serialize(resp1, body1);
            _hall[id1] = 0;
            _online_user->broadcast_to_hall(body1);
            //让id2状态回到0，不需要弹窗
            Json::Value resp2;
            std::string body2;
            resp2["optype"] = "change";
            resp2["id"] = id2;
            resp2["status"] = 0;
            json_util::serialize(resp2, body2);
            _hall[id2] = 0;
            _online_user->broadcast_to_hall(body2);
        }
        void handle_request(Json::Value &req){
            std::unique_lock<std::mutex> lock(_mutex);
            //事件派发
            std::string request = req["optype"].asString();
            if(request == "invite"){
                handle_invite(req);
            }
            else if(request == "agree"){
                handle_agree(req);
            }
            else if(request == "disagree"){
                handle_disagree(req);
            }
            else if(request == "cancel"){
                handle_cancel(req);
            }
        }
        void handle_exit(const std::string &id){
            std::unique_lock<std::mutex> lock(_mutex);
            _hall.erase(id);
            std::string body;
            Json::Value resp;
            
            resp["optype"] = "change";
            resp["id"] = id;
            resp["status"] = -1;
            //广播这个人的退出信息
            if(_online_user->is_in_game_hall(id)){
                _online_user->exit_game_hall(id);
            }//这里是强退，房间退出的逻辑，在外面写
            else if(_online_user->is_in_game_room(id)){
                _online_user->exit_game_room(id);
            }
            json_util::serialize(resp, body);
            _online_user->broadcast_to_hall(body);
        }
        //将指定信息广播给大厅中所有玩家
        void broadcast(Json::Value &rsp){
            //1.序列化
            std::string body;
            json_util::serialize(rsp, body);
            Json::Value tmp[128];
            //2.获取用户连接
            int n = _online_user->show_all_hall("", tmp);
            //3.发送响应信息，不会发给在对战的玩家
            for(int i=0;i<n;++i){
                wsserver_t::connection_ptr conn  = _online_user->get_conn_from_hall(tmp[i]["id"].asString());
                if(conn.get() != nullptr && _hall[tmp[i]["id"].asString()] != 3){
                    conn->send(body);
                }
            }
            return;
        }
        //这个函数要完成退出入大厅的操作，首先我们需要
        //让id1的状态变为0, id1和id2计数增加，再把这两个新的数据往大厅广播
        void exit_room_2(const std::string &id1, const std::string &id2, room_ptr rp){
            _hall[id1] = 0;

            //数据库的更新
            if(rp->status() == GAME_START){
                _tb_user->lose(id1);
                _tb_user->win(id2);
            }
            //广播给大厅
            Json::Value json_id1;
            Json::Value json_id2;
            json_id1["optype"] = "change";
            json_id2["optype"] = "change";
            json_id1["status"] = 0;
            json_id2["status"] = 3;
            _tb_user->select_by_id(id1, json_id1);
            _tb_user->select_by_id(id2, json_id2);
            broadcast(json_id1);
            broadcast(json_id2);
            //这里广播完之后，调房间函数，发送id2胜利的消息给id2，房间里只剩id2了
            //现在连接仍然可以通过om的房间map获取
            Json::Value tmp;
            if(rp->status() == GAME_START){
                tmp["optype"] = "win";
            }
            else tmp["optype"] = "leave";
            tmp["id"] = id2;
            tmp["room_id"] = rp->id();
            tmp["_player_count"] = 1;
            rp->minus_people();
            if(rp->status() == GAME_START){
                rp->handle_request(tmp);
            }
            else{
                auto conn = _online_user->get_conn_from_room(id2);
                if(conn.get() != nullptr){
                    std::string body;
                    json_util::serialize(tmp, body);
                    conn->send(body);
                }
            }
        }
        void exit_room_1(const std::string &id1, const std::string &id2, room_ptr rp){
            (void)id2;
            (void)rp;
            _hall[id1] = 0;
            //广播给大厅
            Json::Value json_id1;
            json_id1["optype"] = "change";
            _tb_user->select_by_id(id1, json_id1);
            json_id1["status"] = 0;
            broadcast(json_id1);
        }
};