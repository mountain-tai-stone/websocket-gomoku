#pragma once
#include "hall.hpp"

#include <cctype>

#define WWWROOT "./wwwroot/"

class gobang_server{
    private:
        std::string _web_root;//静态资源根目录
        user_table _ut;
        online_manager _om;
        room_manager _rm;
        session_manager _sm;
        wsserver_t _wssrv;
        hall_manager _hm;
    private:
        // 与前端保持一致：1–32 位字母、数字、下划线或连字符。
        static bool valid_username(const std::string &id){
            if(id.empty() || id.size() > 32){
                return false;
            }
            for(std::string::const_iterator it = id.begin(); it != id.end(); ++it){
                unsigned char ch = static_cast<unsigned char>(*it);
                if(!std::isalnum(ch) && *it != '_' && *it != '-'){
                    return false;
                }
            }
            return true;
        }
        static bool valid_password(const std::string &password){
            return password.size() >= 6 && password.size() <= 18;
        }
        //静态资源（页面）请求处理函数
        void file_handler(wsserver_t::connection_ptr &conn){
            //1.获取请求的文件路径
            websocketpp::http::parser::request req = conn->get_request();
            std::string uri = req.get_uri();

            // 拒绝路径穿越：静态资源只能从 wwwroot 下读取。
            if(uri.find("..") != std::string::npos || uri.find('\\') != std::string::npos){
                std::string body;
                file_util::read("./wwwroot/404.html", body);
                conn->set_status(websocketpp::http::status_code::not_found);
                conn->set_body(body);
                return;
            }

            //2.组合出文件的实际路径，即相对根目录+uri
            std::string realpath = _web_root + uri;

            //3.如果请求的是个目录，增加一个后缀 login.html
            if(realpath.back() == '/') realpath += "login.html";

            //4.读取文件内容，读取失败返回404页面
            std::string body;
            bool ret = file_util::read(realpath, body);
            if(ret == false){
                DLOG("请求资源：%s, 失败", uri.c_str());
                file_util::read("./wwwroot/404.html", body);
                conn->set_status(websocketpp::http::status_code::not_found);
            }
            else conn->set_status(websocketpp::http::status_code::ok);

            //5.设置响应正文
            conn->set_body(body);
        }
        //注册请求处理函数（请求正文：{"id":"用户名", "password":"密码"}）
        void reg(wsserver_t::connection_ptr &conn){
            //1.获取请求正文
            std::string req_body = conn->get_request_body();
            //2.反序列化：统一用 id 表示用户名，与 user 表的 id 字段保持一致
            Json::Value user_info;
            Json::Value resp_json;
            std::string resp_body;
            bool ret = json_util::unserialize(req_body, user_info);
            if(ret == false){
                DLOG("反序列化注册信息失败");
                resp_json["result"] = false;
                resp_json["reason"] = "请求的正文格式错误";
                json_util::serialize(resp_json, resp_body);
                conn->set_status(websocketpp::http::status_code::bad_request);
                conn->append_header("Content-Type", "application/json");
            }//3.校验字段：id、password 必须是符合长度与字符集要求的字符串
            else if(user_info["id"].isString() == false ||
                    user_info["password"].isString() == false ||
                    valid_username(user_info["id"].asString()) == false ||
                    valid_password(user_info["password"].asString()) == false){
                DLOG("注册信息格式错误");
                resp_json["result"] = false;
                resp_json["reason"] = "用户名需为 1–32 位字母、数字、下划线或连字符，密码需为 6–18 位";
                json_util::serialize(resp_json, resp_body);
                conn->set_status(websocketpp::http::status_code::bad_request);
                conn->append_header("Content-Type", "application/json");
            }//4.进行数据库的用户新增操作
            else{
                bool ret = _ut.insert(user_info);
                if(ret == false){
                    DLOG("用户名重复");
                    resp_json["result"] = false;
                    resp_json["reason"] = "用户名重复";
                    json_util::serialize(resp_json, resp_body);
                    conn->set_status(websocketpp::http::status_code::bad_request);
                    conn->append_header("Content-Type", "application/json");
                }
                else {
                    conn->set_status(websocketpp::http::status_code::ok);
                    resp_json["result"] = true;
                    resp_json["reason"] = "注册成功";
                    json_util::serialize(resp_json, resp_body);
                    conn->append_header("Content-Type", "application/json");
                }
            }
            //5.成功返回200，失败返回400
            conn->set_body(resp_body);
        }
        //登录请求处理函数（请求正文同样用 {"id":"用户名", "password":"密码"}）
        void login(wsserver_t::connection_ptr &conn){
            std::string req_body = conn->get_request_body();
            //1.获取请求正文，得到用户名和密码
            Json::Value login_info;//浏览器信息反序列化的内容
            Json::Value resp_json;//传给浏览器的json
            std::string resp_body;//传给浏览器的string
            bool ret = json_util::unserialize(req_body, login_info);
            if(ret == false){
                DLOG("反序列化登录信息失败");
                resp_json["result"] = false;
                resp_json["reason"] = "反序列化登录信息失败";
                json_util::serialize(resp_json, resp_body);
                conn->set_status(websocketpp::http::status_code::bad_request);
                conn->append_header("Content-Type", "application/json");
            }//2.校验正文完整性，进行数据库的用户信息验证，验证失败返回400
            else if(login_info["id"].isString() == false ||
                    login_info["password"].isString() == false ||
                    valid_username(login_info["id"].asString()) == false ||
                    login_info["password"].asString().empty()){
                DLOG("登录数据不完整");
                resp_json["result"] = false;
                resp_json["reason"] = "登录数据不完整";
                json_util::serialize(resp_json, resp_body);
                conn->set_status(websocketpp::http::status_code::bad_request);
                conn->append_header("Content-Type", "application/json");
            }
            else if(_om.is_in_game_hall(login_info["id"].asString()) == true || _om.is_in_game_room(login_info["id"].asString()) == true){
                DLOG("用户已登录");
                resp_json["result"] = false;
                resp_json["reason"] = "用户已登录";
                json_util::serialize(resp_json, resp_body);
                conn->set_status(websocketpp::http::status_code::bad_request);
                conn->append_header("Content-Type", "application/json");
            }
            else{
                ret = _ut.login(login_info);
                if(ret == false){
                    DLOG("无该用户或用户密码错误");
                    resp_json["result"] = false;
                    resp_json["reason"] = "无该用户或用户密码错误";
                    json_util::serialize(resp_json, resp_body);
                    conn->set_status(websocketpp::http::status_code::bad_request);
                    conn->append_header("Content-Type", "application/json");
                }//3.如果验证成功，给客户端创建session
                else{
                    session_ptr ssp = _sm.create_session(login_info["id"].asString(), LOGIN);
                    if(ssp.get() == nullptr){
                        DLOG("创建会话失败");
                        resp_json["result"] = false;
                        resp_json["reason"] = "创建会话失败";
                        json_util::serialize(resp_json, resp_body);
                        conn->set_status(websocketpp::http::status_code::internal_server_error);
                        conn->append_header("Content-Type", "application/json");
                    }
                    else{//4.设置响应头部：Set-Cookie，讲sessionid通过cookie返回
                        _sm.set_session_expire_time(ssp->ssid(), SESSION_TIMEOUT);
                        resp_json["result"] = true;
                        resp_json["reason"] = "登录成功";
                        json_util::serialize(resp_json, resp_body);
                        std::string cookie_ssid = "SSID=" + std::to_string(ssp->ssid());
                        conn->append_header("Set-Cookie", cookie_ssid);
                        conn->set_status(websocketpp::http::status_code::ok);
                        conn->append_header("Content-Type", "application/json");

                        std::string id = login_info["id"].asString();
                    }
                }
            }
            conn->set_body(resp_body);
        }
        bool get_cookie_val(const std::string &cookie_str,const std::string &key, std::string &val){
            std::string sep = "; ";
            std::vector<std::string> cookie_arr;
            string_util::split(cookie_str, sep, cookie_arr);
            for(auto str : cookie_arr){
                std::vector<std::string> tmp_arr;
                string_util::split(str, "=", tmp_arr);
                if(tmp_arr.size() != 2){
                    continue;
                }
                if(tmp_arr[0] == key){
                    val = tmp_arr[1];
                    return true;
                }
            }
            return false;
        }
        //用户信息请求处理函数
        void info(wsserver_t::connection_ptr &conn){
            Json::Value users_info;
            std::string body;
            //1.获取Cookie，从Cookie中获取ssid，没有Cookie则让用户重新登录
            std::string cookie_str = conn->get_request_header("Cookie");
            std::string ssid_str;//获取到的ssid
            if(cookie_str.empty()){
                DLOG("Cookie为空，重新登录");
                users_info["result"] = false;
                users_info["reason"] = "Cookie为空，重新登录";
                json_util::serialize(users_info, body);
                conn->append_header("Content-Type", "application/json");
                conn->set_status(websocketpp::http::status_code::bad_request);
            }
            else if(cookie_str.empty() || !get_cookie_val(cookie_str, "SSID", ssid_str) || ssid_str.empty() || ssid_str.find_first_not_of("0123456789") != std::string::npos){
                DLOG("找不到session信息，重新登录");
                users_info["result"] = false;
                users_info["reason"] = "找不到session，重新登录";
                json_util::serialize(users_info, body);
                conn->append_header("Content-Type", "application/json");
                conn->set_status(websocketpp::http::status_code::bad_request);
            }//2.在session管理中查找对应的会话信息，session过期也让用户重新登录
            else{
                session_ptr ssp = _sm.get_session_by_ssid(std::stol(ssid_str));
                if(ssp.get() == nullptr){
                    //session过期
                    DLOG("session过期，重新登录");
                    users_info["result"] = false;
                    users_info["reason"] = "session过期，重新登录";
                    json_util::serialize(users_info, body);
                    conn->append_header("Content-Type", "application/json");
                    conn->set_status(websocketpp::http::status_code::bad_request);
                }
                else{//3.从数据库中取出用户信息，进行序列化发送给客户端
                    users_info["result"] = true;
                    users_info["reason"] = "请求成功";

                    users_info["ids"]         = Json::Value(Json::arrayValue);
                    users_info["total_count"] = Json::Value(Json::arrayValue);
                    users_info["win_count"]   = Json::Value(Json::arrayValue);
                    users_info["statuss"]     = Json::Value(Json::arrayValue);

                    Json::Value tmp_user;
                    //先在数组里加入自己的四条信息
                    std::string id = ssp->get_id();
                    _ut.select_by_id(id, tmp_user);
                    int sta = _hm.check_status_by_id(id);
                    users_info["ids"].append(id);
                    users_info["total_count"].append(tmp_user["total_count"].asInt());
                    users_info["win_count"].append(tmp_user["win_count"].asInt());
                    users_info["statuss"].append(sta);
                    //再加入别人的消息
                    Json::Value others_hall[256];
                    Json::Value others_room[256];
                    int n1 = _om.show_all_hall(id, others_hall);
                    int n2 = _om.show_all_room(id, others_room);
                    for(int i=0;i<n1;++i){
                        users_info["ids"].append(others_hall[i]["id"].asString());
                        users_info["total_count"].append(others_hall[i]["total_count"].asInt());
                        users_info["win_count"].append(others_hall[i]["win_count"].asInt());
                        users_info["statuss"].append(_hm.check_status_by_id(others_hall[i]["id"].asString()));
                    }
                    for(int i=0;i<n2;++i){
                        users_info["ids"].append(others_room[i]["id"].asString());
                        users_info["total_count"].append(others_room[i]["total_count"].asInt());
                        users_info["win_count"].append(others_room[i]["win_count"].asInt());
                        users_info["statuss"].append(_hm.check_status_by_id(others_room[i]["id"].asString()));
                    }

                    json_util::serialize(users_info, body);
                    conn->append_header("Content-Type", "application/json");
                    conn->set_status(websocketpp::http::status_code::ok);
                
                    //4.刷新session的过期时间
                    _sm.set_session_expire_time(ssp->ssid(), SESSION_FOREVER);
                }
            }
            conn->set_body(body);
        }
        void http_callback(websocketpp::connection_hdl hdl){
            wsserver_t::connection_ptr conn = _wssrv.get_con_from_hdl(hdl);
            websocketpp::http::parser::request req = conn->get_request();
            std::string method = req.get_method();
            std::string uri = req.get_uri();
            
            if(method == "POST" && uri == "/reg") {
                return reg(conn);
            }
            else if(method == "POST" && uri == "/login"){
                return login(conn);
            }
            else if(method == "GET" && uri == "/info"){
                return info(conn);
            }//实现游戏大厅的专门数据渲染，也许后续要转成websocket的长连接形式
            // else if(method == "GET" && uri == "/hall.html"){
            //     return into_hall(conn);
            // }
            return file_handler(conn);
        }
        
        void wsopen_hall(wsserver_t::connection_ptr &conn){
            Json::Value resp;
            std::string body;
            std::string cookie_str = conn->get_request_header("Cookie");
            std::string ssid_str;//获取到的ssid
            //看看Cookie能不能正确获取
            if(cookie_str.empty() || !get_cookie_val(cookie_str, "SSID", ssid_str) || ssid_str.empty() || ssid_str.find_first_not_of("0123456789") != std::string::npos){
                DLOG("不合法的Cookie");
                resp["result"] = false;
                resp["reason"] = "WebSocket长连接建立失败，原因：不合法的Cookie";
                return;
            }

            //检验会话的存在并且设置持久化
            session_ptr ssp = _sm.get_session_by_ssid(std::stol(ssid_str));
            if(ssp.get() == nullptr){
                DLOG("大厅长连接：会话不存在或已过期");
                conn->close(websocketpp::close::status::policy_violation, "session expired");
                return;
            }
            _sm.set_session_expire_time(ssp->ssid(), SESSION_FOREVER);
            std::string id = ssp->get_id();
            _om.enter_game_hall(id, conn);

            resp["optype"] = "into";
            resp["result"] = true;
            resp["reason"] = "WebSocket长连接建立成功";
            json_util::serialize(resp, body);
            conn->send(body);

            //在hall里添加自己的在线信息, hall会进行广播操作
            _hm.into_hall(id);
        }
        //长连接建立成功之后的处理函数
        void wsopen_callback(websocketpp::connection_hdl hdl){
            wsserver_t::connection_ptr conn = _wssrv.get_con_from_hdl(hdl);
            websocketpp::http::parser::request req = conn->get_request();
            std::string uri = req.get_uri();
            if(uri == "/hall"){//代表用户要建立大厅的长连接
                wsopen_hall(conn);
            }
        }
        //并不区分大厅断开还是房间断开
        void wsclose_callback(websocketpp::connection_hdl hdl){
            auto conn = _wssrv.get_con_from_hdl(hdl);

            // 1.先反查身份（必须在 handle_exit 之前做，因为 handle_exit 会把在线表里的记录删掉）
            std::string id = _om.get_id_by_conn(conn);
            if(id.empty()) return;                  // 没登记过的连接（握手就被拒的）

            do_exit_game(id);
        }

        void wsmessage_callback(websocketpp::connection_hdl hdl, wsserver_t::message_ptr msg){
            //先拿到id
            auto conn = _wssrv.get_con_from_hdl(hdl);
            std::string id = _om.get_id_by_conn(conn);

            //分析长连接信息，要么是大厅的邀请、拒绝，要么是房间的下棋、聊天，无论如何都有optype
            std::string str_msg = msg->get_payload();
            Json::Value js_msg;
            json_util::unserialize(str_msg, js_msg);
            if(js_msg["optype"].isNull()){
                DLOG("Json信息缺乏optype字段");
                return;
            }

            //接着根据optype字段来分发任务
            if(js_msg["optype"].asString() == "invite"){
                //这个id必须在房间内且状态为0
                if(id.empty() || _om.is_in_game_hall(id) == 0 || _hm.check_status_by_id(id) != 0){
                    DLOG("发起请求的用户不合法");
                    return;
                }
                std::string id2 = js_msg["id2"].asString();
                //被邀请的用户必须在房间内而且必须状态为0
                if(id2.empty() || _om.is_in_game_hall(id2) == 0 || _hm.check_status_by_id(id2) != 0){
                    DLOG("邀请的用户不合法");
                    return;
                }
                js_msg["id1"] = id;
                _hm.handle_request(js_msg);
            }
            else if(js_msg["optype"].asString() == "disagree"){
                //这个id必须在房间内且状态为2
                if(id.empty() || _om.is_in_game_hall(id) == 0 || _hm.check_status_by_id(id) != 2){
                    DLOG("发起拒绝的用户不合法");
                    return;
                }
                std::string id2 = js_msg["id2"].asString();
                //被拒绝的用户必须在房间内而且必须状态为1
                if(id2.empty() || _om.is_in_game_hall(id2) == 0 || _hm.check_status_by_id(id2) != 1){
                    DLOG("被拒绝的用户不合法");
                    _hm.reset_by_id(id);
                    return;
                }
                js_msg["id1"] = id;
                _hm.handle_request(js_msg);
            }
            else if(js_msg["optype"].asString() == "agree"){
                //这个id必须在房间内且状态为2
                if(id.empty() || _om.is_in_game_hall(id) == 0 || _hm.check_status_by_id(id) != 2){
                    DLOG("发起同意的用户不合法");
                    return;
                }
                std::string id2 = js_msg["id2"].asString();
                //被同意的用户必须在房间内而且必须状态为1
                if(id2.empty() || _om.is_in_game_hall(id2) == 0 || _hm.check_status_by_id(id2) != 1){
                    DLOG("被同意的用户不合法");
                    _hm.reset_by_id(id);
                    return;
                }
                js_msg["id1"] = id;
                _hm.handle_request(js_msg);
            }
            else if(js_msg["optype"].asString() == "cancel"){
                //这个id必须在房间内且状态为1
                if(id.empty() || _om.is_in_game_hall(id) == 0 || _hm.check_status_by_id(id) != 1){
                    DLOG("发起取消的用户不合法");
                    return;
                }
                std::string id2 = js_msg["id2"].asString();
                js_msg["id1"] = id;
                _hm.handle_request(js_msg);
            }//如果退出房间，浏览器会自己进行一个带着Cookie的访问大厅的操作，无需我来
            else if(js_msg["optype"].asString() == "exit_room"){
                //这个id必须在房间内且状态为3
                if(id.empty() || _om.is_in_game_room(id) == 0 || _hm.check_status_by_id(id) != 3){
                    DLOG("发起退出房间的用户不合法");
                    return;
                }
                room_ptr rp = _rm.get_room_by_uid(id);
                if(rp == nullptr){
                    DLOG("通过用户ID获取房间失败");
                    return;
                }
                if(rp->player_count() == 2){
                    //操作完之后要调两个地方首先hall中状态更新，其次om中状态更新
                    //hall对应用户状态变为0
                    std::string id2 = id == rp->get_white_user()? rp->get_black_user() : rp->get_white_user();
                    _hm.exit_room_2(id, id2, rp);
                    _om.enter_game_hall(id, conn);
                    _om.exit_game_room(id);
                }//此时房间只剩自己了，自己只需要返回大厅即可，先更新自己的状态
                else if(rp->player_count() == 1){
                    _hm.exit_room_1(id, js_msg["id"].asString(), rp);
                    _om.enter_game_hall(id, conn);
                    _om.exit_game_room(id);
                    _rm.remove_room(rp->id());
                }
            }
            else if(js_msg["optype"].asString() == "exit_game"){
                do_exit_game(id);
            }
            else if(js_msg["optype"].asString() == "put_chess"){
                room_ptr rp = _rm.get_room_by_uid(id);
                if(rp == nullptr){
                    DLOG("通过用户ID获取房间失败");
                    return;
                }
                rp->handle_request(js_msg);
                if(!js_msg["broadcast"].isNull()){
                    rp = _rm.get_room_by_uid(id);
                    std::string id2 = (id == rp->get_white_user()) ? rp->get_black_user() : rp->get_white_user();
                    Json::Value json_id1;
                    Json::Value json_id2;
                    _ut.select_by_id(id, json_id1);
                    _ut.select_by_id(id2, json_id2);
                    _hm.broadcast(json_id1);
                    _hm.broadcast(json_id2);
                }
            }
            else if(js_msg["optype"].asString() == "chat"){
                room_ptr rp = _rm.get_room_by_uid(id);
                if(rp == nullptr){
                    DLOG("通过用户ID获取房间失败");
                    return;
                }
                rp->handle_request(js_msg);
            }
        }
        //ai给的退出游戏和意外关闭游戏的统一接口函数
        // 退出游戏：房间判胜 → 清表 → 广播下线 → 清会话（可重复调用）
        void do_exit_game(const std::string &id){
            if(id.empty()) return;
            if(_om.is_in_game_room(id)){
                room_ptr rp = _rm.get_room_by_uid(id);
                if(rp.get() != nullptr){
                    if(rp->player_count() == 2){
                        std::string id2 = (id == rp->get_white_user()) ? rp->get_black_user() : rp->get_white_user();
                        if(rp->status() == GAME_START){
                            // 对局进行中：判对手胜
                            _ut.lose(id);
                            _ut.win(id2);

                            Json::Value json_id2;
                            json_id2["optype"] = "change";
                            json_id2["status"] = 3;
                            _ut.select_by_id(id2, json_id2);
                            _hm.broadcast(json_id2);

                            Json::Value tmp;
                            tmp["optype"]        = "win";
                            tmp["id"]            = id2;
                            tmp["room_id"]       = rp->id();
                            tmp["_player_count"] = 1;
                            rp->minus_people();
                            rp->handle_request(tmp);
                        }
                        else{
                            // 对局已结束：胜负已定，绝不再动数据库
                            Json::Value tmp;
                            tmp["optype"]        = "left";
                            tmp["id"]            = id;
                            tmp["room_id"]       = rp->id();
                            tmp["_player_count"] = 1;
                            rp->minus_people();

                            wsserver_t::connection_ptr oc = _om.get_conn_from_room(id2);
                            if(oc.get() != nullptr){
                                std::string body;
                                json_util::serialize(tmp, body);
                                oc->send(body);
                            }
                        }
                    }
                    else if(rp->player_count() == 1){
                        _rm.remove_room_user(id);
                    }
                    _om.exit_game_room(id);
                }
            }
            if(_om.is_in_game_hall(id)) _om.exit_game_hall(id);
            _hm.handle_exit(id);
            _sm.remove_session_by_id(id);
        }

    public:
        gobang_server(const std::string &host, 
            const std::string &username,
            const std::string &password,
            const std::string &dbname,
            uint16_t port = 3333,
            const std::string &wwwroot = WWWROOT):
            _web_root(wwwroot), _ut(host, username, password, dbname, port), _om(&_ut), _rm(&_ut, &_om), _sm(&_wssrv), _hm(&_ut, &_om, &_rm, &_wssrv){
            //设置日志等级
            _wssrv.set_access_channels(websocketpp::log::alevel::none);//即不输出日志
            //初始化asio调度器
            _wssrv.init_asio();
            //使TCP连接断开重连时，先前的端口信息不会保留使重连被占用
            _wssrv.set_reuse_addr(true);
            //设置回调函数
            _wssrv.set_http_handler(std::bind(&gobang_server::http_callback, this, std::placeholders::_1));
            _wssrv.set_open_handler(std::bind(&gobang_server::wsopen_callback, this, std::placeholders::_1));
            _wssrv.set_close_handler(std::bind(&gobang_server::wsclose_callback, this, std::placeholders::_1));
            _wssrv.set_message_handler(std::bind(&gobang_server::wsmessage_callback, this, std::placeholders::_1, std::placeholders::_2));
        }
    public:
        void start(int port = 8888){
            //设置监听端口
            _wssrv.listen(port);
            //开始获取新连接
            _wssrv.start_accept();
            //启动服务器
            DLOG("服务器启动成功");
            _wssrv.run();
        }
};