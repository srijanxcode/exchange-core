#pragma once
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <boost/beast/websocket.hpp>
#include <memory>
#include <set>
#include <mutex>
#include <string>
#include <iostream>
#include <functional>
#include <thread>

namespace asio      = boost::asio;
namespace beast     = boost::beast;
namespace websocket = beast::websocket;
using tcp           = asio::ip::tcp;

class WsSession : public std::enable_shared_from_this<WsSession> {
public:
    websocket::stream<beast::tcp_stream> ws;

    explicit WsSession(tcp::socket socket)
        : ws(std::move(socket)) {}

    void start() {
        asio::dispatch(ws.get_executor(),
            beast::bind_front_handler(&WsSession::doRead, shared_from_this()));
    }

    void send(const std::string& msg) {
        auto self = shared_from_this();
        asio::post(ws.get_executor(), [self, msg]() {
            bool idle = self->queue.empty();
            self->queue.push_back(msg);
            if (idle) self->doWrite();
        });
    }
    std::function<void(const std::string&)> onMessage;

private:
    beast::flat_buffer buf;
    beast::http::request<beast::http::string_body> req;
    std::vector<std::string> queue;

    void doRead() {
        beast::http::async_read(ws.next_layer(), buf, req,
            beast::bind_front_handler(&WsSession::onRead, shared_from_this()));
    }

    void onRead(beast::error_code ec, std::size_t) {
        if (ec) { std::cerr << "read: " << ec.message() << "\n"; return; }
        ws.set_option(websocket::stream_base::decorator(
            [](websocket::response_type& res) {
                res.set(beast::http::field::server, "exchange-core/1.0");
            }));
        ws.async_accept(req,
            beast::bind_front_handler(&WsSession::onAccept, shared_from_this()));
    }

    void onAccept(beast::error_code ec) {
        if (ec) { std::cerr << "accept: " << ec.message() << "\n"; return; }
        doRecv();
    }

    void doRecv() {
        ws.async_read(buf,
            beast::bind_front_handler(&WsSession::onRecv, shared_from_this()));
    }

    void onRecv(beast::error_code ec, std::size_t bytes) {
    if (ec == websocket::error::closed) return;
    if (ec) return;
    if (onMessage) {
        std::string msg = beast::buffers_to_string(buf.data());
        onMessage(msg);
    }
    buf.consume(buf.size());
    doRecv();
}

    void doWrite() {
        ws.async_write(asio::buffer(queue.front()),
            beast::bind_front_handler(&WsSession::onWrite, shared_from_this()));
    }

    void onWrite(beast::error_code ec, std::size_t) {
        if (ec) return;
        queue.erase(queue.begin());
        if (!queue.empty()) doWrite();
    }
};

class WsServer {
public:
    std::function<void(std::shared_ptr<WsSession>)> onConnect;

    WsServer(asio::io_context& ioc, uint16_t port)
        : ioc(ioc), acceptor(ioc, tcp::endpoint(tcp::v4(), port)) {
        acceptor.set_option(asio::socket_base::reuse_address(true));
        accept();
    }

    void broadcast(const std::string& msg) {
        std::lock_guard<std::mutex> lock(mtx);
        for (auto& s : sessions) s->send(msg);
    }

    void addSession(std::shared_ptr<WsSession> s) {
        std::lock_guard<std::mutex> lock(mtx);
        sessions.insert(s);
    }

private:
    asio::io_context&                        ioc;
    tcp::acceptor                            acceptor;
    std::set<std::shared_ptr<WsSession>>     sessions;
    std::mutex                               mtx;

    void accept() {
        acceptor.async_accept(asio::make_strand(ioc),
            beast::bind_front_handler(&WsServer::onAccept, this));
    }

    void onAccept(beast::error_code ec, tcp::socket socket) {
        if (!ec) {
            auto session = std::make_shared<WsSession>(std::move(socket));
            addSession(session);
            session->start();
            std::thread([this, session]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
                if (onConnect) onConnect(session);
            }).detach();
        }
        accept();
    }
};