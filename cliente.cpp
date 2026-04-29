#include <iostream>
#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>
#include <boost/bind/bind.hpp>
#include <boost/system/error_code.hpp>
#include <boost/thread/thread.hpp>
#include <csignal>
#include <fstream>

using namespace boost::asio;
using ip::tcp;
using std::string;
using std::cout;
using std::cin;
using std::endl;

// Variable global para manejar la señal de interrupción
bool running = true;
std::string User;

void signal_handler(int) {
    cout << "\nRecibida señal de interrupción. Cerrando cliente..." << endl;
    running = false;
}

class ClientSession : public std::enable_shared_from_this<ClientSession> {
public:
    ClientSession(io_context& io_service, ssl::context& ssl_context)
        : socket_(io_service, ssl_context), strand_(make_strand(io_service)) {}

    void start(const string& host, unsigned short port) {
        boost::system::error_code ec;
        tcp::endpoint endpoint(boost::asio::ip::make_address(host, ec), port);
    
        if (ec) {
            std::cerr << "Error en la dirección IP: " << ec.message() << std::endl;
            return;
        }
    
        socket_.lowest_layer().async_connect(endpoint,
            boost::bind(&ClientSession::handle_connect, this,
                        boost::asio::placeholders::error));
    }
        

private:
    void handle_resolve(const boost::system::error_code& err, tcp::resolver::results_type endpoints) {
        if (!err) {
            auto self(shared_from_this());
            boost::asio::async_connect(socket_.lowest_layer(), endpoints,
                boost::bind(&ClientSession::handle_connect, self,
                            boost::asio::placeholders::error));
        } else {
            std::cerr << "Error en la resolución de DNS: " << err.message() << std::endl;
        }
    }

    void handle_connect(const boost::system::error_code& err) {
        if (!err) {
            cout << "Conectado al servidor, iniciando handshake SSL..." << endl;
            socket_.async_handshake(ssl::stream_base::client,
                boost::bind(&ClientSession::handle_handshake, this, boost::asio::placeholders::error));
        } else {
            std::cerr << "Error en la conexión: " << err.message() << " (" << err.value() << ")" << std::endl;
        }
    }
    

    void handle_handshake(const boost::system::error_code& err) {
        if (!err) {
            cout << "Handshake SSL exitoso." << endl;
            start_reading();
            start_writing();
        } else {
            std::cerr << "Error en el handshake SSL: " << err.message() << std::endl;
        }
    }

    void start_reading() {
        auto self(shared_from_this());
        socket_.async_read_some(boost::asio::buffer(data_),
            boost::asio::bind_executor(strand_,
                boost::bind(&ClientSession::handle_read, self,
                            boost::asio::placeholders::error,
                            boost::asio::placeholders::bytes_transferred)));
    }

    void handle_read(const boost::system::error_code& err, std::size_t bytes_transferred) {
        if (!err) {
            cout << string(data_.data(), bytes_transferred) << endl;
            start_reading();
        } else {
            std::cerr << "Error en lectura: " << err.message() << std::endl;
            shutdown_ssl();
        }
    }

    void start_writing() {
        boost::thread writer_thread([this]() {
            while (true) {
                string msg;
                std::getline(cin, msg);
                if (msg == "exit") {
                    cout << "Cerrando conexión..." << endl;
                    shutdown_ssl();
                    break;
                }else if (msg == "")
                {
                    continue;
                }
                
                msg += '\n';
                send_message(User + ":" + msg);
            }
        });
        writer_thread.detach();
    }

    void send_message(const string& message) {
        boost::asio::async_write(socket_, boost::asio::buffer(message),
            boost::asio::bind_executor(strand_,
                boost::bind(&ClientSession::handle_write, this,
                            boost::asio::placeholders::error)));
    }

    void handle_write(const boost::system::error_code& err) {
        if (err) {
            std::cerr << "Error en escritura: " << err.message() << std::endl;
            shutdown_ssl();
        }
    }

    void shutdown_ssl() {
        auto self(shared_from_this());
        socket_.async_shutdown(
            [this, self](const boost::system::error_code& ec) {
                if (ec) {
                    std::cerr << "Error al cerrar el socket SSL: " << ec.message() << std::endl;
                }
                socket_.lowest_layer().close();
                running = false;
            });
    }

    ssl::stream<tcp::socket> socket_;
    boost::asio::strand<boost::asio::io_context::executor_type> strand_;
    std::array<char, 1024> data_;
    char input_buffer_[1024];
};

int main() {

    cout << "Escribe tu nombre de usuario:";
    cin >> User;

    std::string logo;
    std::ifstream logo_file("logo.txt");
    if (logo_file.is_open()) {
        logo.assign((std::istreambuf_iterator<char>(logo_file)),
                     std::istreambuf_iterator<char>());
        logo_file.close();
    } else {
        std::cerr << "Error: No se pudo abrir el archivo logo.txt" << std::endl;
    }

    std::cout << logo << "\n" << endl;

    try {
        // Configurar el manejador de señales
        std::signal(SIGINT, signal_handler);

        io_context io_service;
        ssl::context ssl_context(ssl::context::tlsv12_client);

        // Configuración de OpenSSL
        ssl_context.set_default_verify_paths();
        ssl_context.set_verify_mode(ssl::verify_none);


        // Callback para verificar el certificado del servidor
        ssl_context.set_verify_callback([](bool preverified, ssl::verify_context& ctx) -> bool {
            if (!preverified) {
                std::cerr << "Certificado del servidor no verificado." << std::endl;
                return false;
            }
            X509* cert = X509_STORE_CTX_get_current_cert(ctx.native_handle());
            if (cert) {
                char subject_name[256];
                X509_NAME_oneline(X509_get_subject_name(cert), subject_name, sizeof(subject_name));
                cout << "Certificado del servidor verificado: " << subject_name << endl;
            }
            return true;
        });

        auto client = std::make_shared<ClientSession>(io_service, ssl_context);
        client->start("127.0.0.1", 1234);

        boost::thread network_thread([&io_service]() { io_service.run(); });
        

        cout << "Escribe un mensaje (o 'exit' para salir) \n";

        network_thread.join();
    } catch (std::exception& e) {
        std::cerr << "Excepción: " << e.what() << std::endl;
    }
    return 0;
}
