#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <vector>
#include <string>

class Client{
private:
    char* server_ip;
    SOCKET clientSocket;
    char* error_buffer;

    const PORT_ID = 31109;

    struct object{
        auto key;
        auto value;
    }

    enum flags{
        int flag_id;
        std::vector<object> object;
    };

    public:
        bool initiate_connexion(char* ip);
        char* empty_error_buffer();
};
