#include <iostream>
#include <vector>
#include <memory>
#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>
#include <boost/asio/strand.hpp>

#define CERT_FILE "cert.pem"
#define KEY_FILE "key.pem"

using namespace boost::asio;
using ip::tcp;

class ChatSession;
class ChatServer;

// Lista de clientes conectados
std::vector<std::shared_ptr<ChatSession>> clients;

// Clase que maneja una sesión de chat con un cliente
class ChatSession : public std::enable_shared_from_this<ChatSession> {
private:
    ssl::stream<tcp::socket> socket_; // Socket SSL para la comunicación segura
    boost::asio::strand<io_context::executor_type> strand_; // Strand para sincronizar operaciones
    char data_[1024]; // Buffer para recibir mensajes

public:
    ChatSession(io_context& io_service, ssl::context& ctx)
        : socket_(io_service, ctx), strand_(io_service.get_executor()) {}

    ssl::stream<tcp::socket>& socket() {
        return socket_;
    }

    void start() {
        auto self(shared_from_this());
        socket_.async_handshake(ssl::stream_base::server,
            boost::asio::bind_executor(strand_,
                [this, self](boost::system::error_code ec) {
                    if (!ec) {
                        clients.push_back(shared_from_this());
                        std::cout << "Handshake SSL exitoso." << std::endl;
                        read();
                    } else {
                        std::cerr << "Error en handshake SSL: " << ec.message() << std::endl;
                    }
                }));
    }

    void read() {
        auto self(shared_from_this());
        socket_.async_read_some(
            buffer(data_, 1024),
            boost::asio::bind_executor(strand_,
                [this, self](boost::system::error_code ec, std::size_t length) {
                    if (!ec) {
                        std::string message(data_, length);
                        broadcast(message);
                        read();
                    } else {
                        remove_client();
                    }
                }));
    }

    void broadcast(const std::string& message) {
        auto self(shared_from_this());
        for (auto& client : clients) {
            if (client != self) {
                client->write(message);
            }
        }
    }

    void write(const std::string& message) {
        auto self(shared_from_this());
        boost::asio::async_write(socket_, buffer(message),
            boost::asio::bind_executor(strand_,
                [this, self](boost::system::error_code ec, std::size_t /*length*/) {
                    if (ec) {
                        std::cerr << "Error enviando mensaje: " << ec.message() << std::endl;
                    }
                }));
    }

    void remove_client() {
        clients.erase(std::remove(clients.begin(), clients.end(), shared_from_this()), clients.end());
        socket_.lowest_layer().close();
    }
};

// Clase para manejar el servidor de chat
class ChatServer {
private:
    tcp::acceptor acceptor_; // Aceptador de conexiones
    io_context& io_service_;
    ssl::context& ssl_ctx_;

public:
    ChatServer(io_context& io_service, ssl::context& context)
        : acceptor_(io_service, tcp::endpoint(tcp::v4(), 1234)), io_service_(io_service), ssl_ctx_(context) {
        start_accept();
    }

    void start_accept() {
        auto session = std::make_shared<ChatSession>(io_service_, ssl_ctx_);
        acceptor_.async_accept(session->socket().lowest_layer(),
            [this, session](boost::system::error_code ec) {
                if (!ec) {
                    session->socket().lowest_layer().set_option(tcp::no_delay(true));
                    session->start();
                } else {
                    std::cerr << "Error aceptando conexión: " << ec.message() << std::endl;
                }
                start_accept();
            });
    }
};

int main() {
    try {
        io_context io_service;
        ssl::context ssl_context(ssl::context::tlsv12_server);

        // Configuración de SSL
        ssl_context.set_options(
            ssl::context::default_workarounds |
            ssl::context::no_sslv2 |
            ssl::context::no_sslv3 |
            ssl::context::single_dh_use
        );

        // Cargar certificado y clave
        ssl_context.use_certificate_file(CERT_FILE, ssl::context::pem);
        ssl_context.use_private_key_file(KEY_FILE, ssl::context::pem);

        ChatServer server(io_service, ssl_context);

        std::cout << "Servidor de chat iniciado. Esperando conexiones..." << std::endl;

        io_service.run();
    } catch (const std::exception& e) {
        std::cerr << "Excepción: " << e.what() << std::endl;
    }
    return 0;
}
