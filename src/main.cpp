#include <crow.h>
#include <poker/Deck.hpp>
#include <iostream>
int main() {

    poker::Deck deck;
    deck.shuffle();
    for (int i = 0; i < 5; ++i) std::cout << deck.deal().str() << ' ';
    
    std::cout << '\n';
    crow::SimpleApp app;

    // обычная страница, чтобы проверить, что сервер жив
    CROW_ROUTE(app, "/")([] { return "poker server works"; });

    // WebSocket-эхо
    CROW_WEBSOCKET_ROUTE(app, "/ws")
      .onopen([](crow::websocket::connection& conn) {
          CROW_LOG_INFO << "игрок подключился";
      })
      .onmessage([](crow::websocket::connection& conn,
                    const std::string& data, bool is_binary) {
          conn.send_text("получил: " + data);
      })
      .onclose([](crow::websocket::connection& conn,
                  const std::string& reason, uint16_t code) {
          CROW_LOG_INFO << "игрок вышел";
      });

    app.port(8080).run();   // всегда последней строкой, она блокирует выполнение
}