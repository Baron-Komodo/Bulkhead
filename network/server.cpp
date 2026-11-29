#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include "server.h"
#include <thread>

// FLAG DICTIONNARY
// 1 - boat_movement, ex: 1$<boat_id><posX><posY>
// 2 - marchandise, ex: 2$<departure_port_id><arrival_port_id>


#pragma comment(lib, "ws2_32.lib")


bool Server::broadcast(auto information, int transmission_type, int flag)const{

}

// on va chercher le socket du client pour ensuite lui envoyer une information
bool Server::sendUDP(char* information, SOCKET client, int flag)const{
    const char* reply = std::to_string(flag);
    send(clientSocket, reply, static_cast<int>(strlen(reply)), 0);
}

std::string Server::listenUDP(){
    SOCKET clientSocket = accept(listenSocketUDP, nullptr, nullptr);
    players[clientSocket] = incremented_id;
    incremented_id ++;

    if (clientSocket != INVALID_SOCKET) {
        char buffer[1024]{};
        int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            std::cout << std::to_string(SOCKET) << " : " << buffer << "\n";
            return std::to_string(buffer);

            const char* reply = "Bonjour depuis le serveur Windows !";
            send(clientSocket, reply, static_cast<int>(strlen(reply)), 0);
        }
        // closesocket(clientSocket);
    }
}


void Server::closeServer(){
    closesocket(listenSocketUDP);
    WSACleanup();
}

bool Server::initiateConnexionUDP(){
WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "Echec WSAStartup\n";
        return 1;
    }

    listenSocketUDP = socket(AF_INET, SOCK_DGRAM, IPPROTO_TCP);
    if (listenSocketUDP == INVALID_SOCKET) {
        std::cerr << "Echec creation socket\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(8080);

    if (bind(listenSocketUDP, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "Echec bind\n";
        closesocket(listenSocketUDP);
        WSACleanup();
        return 1;
    }
    if (listen(listenSocketUDP, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "Echec listen\n";
        closesocket(listenSocketUDP);
        WSACleanup();
        return 1;
    }

    std::cout << "Server started port: 31109\n" ;
    return 0;
}

int main() {



    return 0;
}
