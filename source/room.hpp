#pragma once
#include "online.hpp"
#include <vector>

typedef enum {GAME_START, GAME_OVER} room_status;
#define BOARD_ROW 15
#define BOARD_COL 15
#define CHESS_WHITE 1
#define CHESS_BLACK 2

class room{
    private:
        int _room_id;
        room_status _status;
        int _player_count;
        std::string _white_id;
        std::string _black_id;
        user_table *_tb_user;
        online_manager *_online_user;
        std::vector<std::vector<int>> _board;
        std::string _cur_uid;
    private:
        std::string check_win(int row, int col, const std::string &cur_uid){
            int cur = _board[row][col];
            int a1=1,a2=1,a3=1,a4=1;
            std::string res = "";
            //1
            for(int x = row, y = col - 1;y >= 0;--y){
                if(_board[x][y] == cur) ++a1;
                else break;
            }
            for(int x = row, y = col + 1;y < 15;++y){
                if(_board[x][y] == cur) ++a1;
                else break;
            }
            //2
            for(int x = row - 1, y = col - 1;x >= 0 && y >= 0;--x, --y){
                if(_board[x][y] == cur) ++a2;
                else break;
            }
            for(int x = row + 1, y = col + 1;x < 15 && y < 15;++x, ++y){
                if(_board[x][y] == cur) ++a2;
                else break;
            }
            //3
            for(int x = row - 1, y = col;x >= 0;--x){
                if(_board[x][y] == cur) ++a3;
                else break;
            }
            for(int x = row + 1, y = col;x < 15;++x){
                if(_board[x][y] == cur) ++a3;
                else break;
            }
            //4
            for(int x = row - 1, y = col + 1;x >= 0 && y < 15;--x, ++y){
                if(_board[x][y] == cur) ++a4;
                else break;
            }
            for(int x = row + 1, y = col - 1;x < 15 && y >= 0;++x, --y){
                if(_board[x][y] == cur) ++a4;
                else break;
            }
            if(std::max({a1, a2, a3, a4}) >= 5){
                res = cur_uid == _white_id ? _white_id : _black_id;
            }
            return res;
        }
    public:
        room(int room_id, user_table *user, online_manager *online_user):
            _room_id(room_id), _status(GAME_START), _player_count(0),
            _tb_user(user), _online_user(online_user),
            _board(BOARD_ROW, std::vector<int>(BOARD_COL, 0)){
                DLOG("房间: %d 创建成功", _room_id);
        }
        ~room(){
            DLOG("房间: %d 销毁", _room_id);
        }
        int id(){return _room_id;}
        room_status status(){return _status;}
        int player_count(){return _player_count;}
        void add_white_user(const std::string &id){_white_id = id;_player_count++;}
        void add_black_user(const std::string &id){_black_id = id;_player_count++;}
        std::string get_white_user(){return _white_id;}
        std::string get_black_user(){return _black_id;}
        std::string white() {return _white_id;}
        std::string black() {return _black_id;}
        //外部操控count
        int minus_people(){
            _player_count -= 1;
            return _player_count;
        }
        //外部操控_cur_uid
        void change_cur_uid(const std::string &id){
            _cur_uid = id;
        }
        //处理下棋动作
        Json::Value handle_chess(Json::Value &req){
            Json::Value json_resp = req;
            int chess_row = json_resp["row"].asInt();
            int chess_col = json_resp["col"].asInt();

            std::string cur_uid = req["id"].asString();
            
            //3.获取走棋位置，判断当前走棋是否合理
            if(_board[chess_row][chess_col] != 0){
                json_resp["optype"] = false;
                json_resp["reason"] = "当前位置已经有了其他棋子！";
                return json_resp;
            }
            _board[chess_row][chess_col] = cur_uid == _white_id ? CHESS_WHITE : CHESS_BLACK;
            //4.判断是否有玩家胜利
            std::string winner_id = check_win(chess_row, chess_col, cur_uid);
            if(winner_id != ""){
                json_resp["reason"] = "五子连珠！";
            }
            json_resp["optype"] = true;
            json_resp["winner"] = winner_id;
            return json_resp;
        }
        //处理聊天动作
        Json::Value handle_chat(Json::Value &req){
            Json::Value json_resp = req;
            //检测消息中是否包含敏感词
            std::string msg = req["message"].asString();
            json_resp["optype"] = "chat_correct";
            size_t pos = msg.find("垃圾");
            if(pos != std::string::npos){
                json_resp["message"] = "消息包含敏感词！";
                return json_resp;
            }
            //广播消息 -- 返回消息
            return json_resp;
        }
        //处理玩家退出房间动作
        void handle_exit(const std::string &id){
            //下棋中退出，则对方胜利，下棋结束了退出，则是正常退出
            Json::Value json_resp;
            //游戏还在进行中，如果有一方退出则对方胜利

            //判他赢，判我输，更新数据库，再发出更新的数据
            if(_status == GAME_START){
                json_resp["optype"] = "put_chess";
                json_resp["result"] = true;
                json_resp["reason"] = "对方掉线，不战而胜！";
                json_resp["room_id"] = _room_id;
                json_resp["uid"] = id;
                json_resp["row"] = -1;
                json_resp["col"] = -1;
                json_resp["winner"] = id == _white_id ? _black_id : _white_id;
                broadcast(json_resp);
            }
            //房间中玩家数量--
            _player_count--;
            return;
        }
        //总的请求处理函数
        void handle_request(Json::Value &req){
            Json::Value json_resp;
            int room_id = req["room_id"].asInt();
            if(room_id != _room_id){
                DLOG("房间号不匹配");
                return;
            }

            std::string optype = req["optype"].asString();

            if(optype == "put_chess"){
                if(_status == GAME_OVER){
                    json_resp["optype"] = false;
                    json_resp["reason"] = "终局后不接受落子";
                    broadcast(json_resp);
                    return;
                }
                if(req["id"].asString() != _cur_uid){
                    json_resp = req;
                    json_resp["optype"] = false;
                    json_resp["reason"] = "不是你的回合";
                    broadcast(json_resp);
                    return;
                }
                json_resp = handle_chess(req);
                if(json_resp["optype"] == false){
                    broadcast(json_resp);
                    return;
                }
                if(json_resp["winner"].asString() != ""){
                    std::string winner_id = json_resp["winner"].asString();
                    std::string loser_id  = (winner_id == _white_id) ? _black_id : _white_id;
                    _tb_user->win(winner_id);
                    _tb_user->lose(loser_id);
                    _status = GAME_OVER;
                    req["broadcast"] = 1;
                }
                _cur_uid = _cur_uid == _white_id ? _black_id : _white_id;
                broadcast(json_resp);
            }
            else if(optype == "chat"){
                json_resp = handle_chat(req);
                broadcast(json_resp);
            }
            else if(optype == "win"){
                std::string id = req["id"].asString();
                auto conn = _online_user->get_conn_from_room(id);
                if(conn.get() != nullptr){
                    std::string body;
                    json_util::serialize(req, body);
                    conn->send(body);
                    _status = GAME_OVER;
                }
            }
            else{
                json_resp["optype"] = optype;
                json_resp["result"] = false;
                json_resp["reason"] = "未知请求类型！";
                broadcast(json_resp);
            }
        }

        //将指定信息广播给游戏房间中所有玩家
        void broadcast(Json::Value &rsp){
            //1.序列化
            std::string body;
            json_util::serialize(rsp, body);
            //2.获取用户连接
            //3.发送响应信息
            wsserver_t::connection_ptr wconn  = _online_user->get_conn_from_room(_white_id);
            if(wconn.get() != nullptr){
                wconn->send(body);
            }
            wsserver_t::connection_ptr bconn  = _online_user->get_conn_from_room(_black_id);
            if(bconn.get() != nullptr){
                bconn->send(body);
            }
            return;
        }
};

using room_ptr = std::shared_ptr<room>;

class room_manager{
    private:
        int _next_rid;
        std::mutex _mutex;
        user_table *_tb_user;
        online_manager *_online_user;
        std::map<int, room_ptr> _rooms;
        std::map<std::string, int> _users;
    public:
        room_manager(user_table *tb_user, online_manager *online_user):
            _next_rid(1), _tb_user(tb_user), _online_user(online_user){
                DLOG("房间管理模块初始化完毕");
            }
        ~room_manager(){
            DLOG("房间管理模块即将销毁");
        }
        room_ptr create_room(const std::string &id1, const std::string &id2){
            //校验两个用户是否都在游戏大厅中
                if(_online_user->is_in_game_hall(id1) == false){
                    DLOG("用户：%s 不在大厅中，房间创建失败", id1.c_str());
                    return room_ptr();
                }
                if(_online_user->is_in_game_hall(id2) == false){
                    DLOG("用户：%s 不在大厅中，房间创建失败", id2.c_str());
                    return room_ptr();
                }
            //创建房间
            std::unique_lock<std::mutex> lock(_mutex);
            room_ptr rp(new room(_next_rid, _tb_user, _online_user));
            rp->add_white_user(id1);//注意到id1永远为白棋，希望发起邀请的人为白棋，如果不是则后边调换顺序即可
            rp->add_black_user(id2);
            rp->change_cur_uid(id2);
            //管理房间信息
            _rooms.insert({_next_rid, rp});
            _users.insert({id1, _next_rid});
            _users.insert({id2, _next_rid});
            //返回房间信息
            ++_next_rid;
            return rp;
        }
        room_ptr get_room_by_rid(int rid){
            std::unique_lock<std::mutex> lock(_mutex);
            auto it = _rooms.find(rid);
            if(it == _rooms.end()){
                return room_ptr();
            }
            return it->second;
        }
        room_ptr get_room_by_uid(const std::string &id){
            std::unique_lock<std::mutex> lock(_mutex);
            auto uit = _users.find(id);
            if(uit == _users.end()){
                return room_ptr();
            }
            auto rit = _rooms.find(uit->second);
            if(rit == _rooms.end()){
                return room_ptr();
            }
            return rit->second;
        }
        void remove_room(int rid){
            //移除map中的share_ptr会自动释放
            room_ptr rp = get_room_by_rid(rid);
            if(rp.get() == nullptr){
                return;
            }
            std::string id1 = rp->get_white_user();
            std::string id2 = rp->get_black_user();

            std::unique_lock<std::mutex> lock(_mutex);
            _users.erase(id1);
            _users.erase(id2);
            _rooms.erase(rid);
        }
        void remove_room_user(const std::string &id){
            room_ptr rp = get_room_by_uid(id);
            if(rp.get() == nullptr){
                return;
            }
            {
                std::unique_lock<std::mutex> lock(_mutex);
                rp->handle_exit(id);
                if(rp->player_count() != 0) return;
            }
            remove_room(rp->id());
            return;
        }
};