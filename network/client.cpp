#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <vector>
#include <string>
#include "client.h"

#pragma comment(lib, "ws2_32.lib")

void send_message(auto& val){

}

char* Client::empty_error_buffer(){
    char* tmep_buffer = error_buffer;
    error_buffer = "";
    return tmep_buffer;
}




bool Client::initiate_connexionTCP(char* ip){
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "Echec WSAStartup\n";
        error_buffer =  "Echec WSAStartup";
        return 1;
    }

    this->clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (clientSocket == INVALID_SOCKET) {
        std::cerr << "Echec creation socket\n";
        error_buffer = "Echec creation socket";
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT_ID);
    inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr);

    if (connect(clientSocket, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "Echec connexion\n";
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }
    return 0;
}

bool Client::initiate_connexionUDP(char* ip){
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "Echec WSAStartup\n";
        error_buffer =  "Echec WSAStartup";
        return 1;
    }

    this->clientSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_TCP);
    if (clientSocket == INVALID_SOCKET) {
        std::cerr << "Echec creation socket\n";
        error_buffer = "Echec creation socket";
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT_ID);
    inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr);

    if (connect(clientSocket, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "Echec connexion\n";
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }
    return 0;
}




int main() {
    const char* message = "Salut serveur !";
    send(clientSocket, message, static_cast<int>(strlen(message)), 0);

    char buffer[1024]{};
    int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
    if (bytesReceived > 0) {
        buffer[bytesReceived] = '\0';
        std::cout << "Reponse : " << buffer << "\n";
    }

    closesocket(clientSocket);
    WSACleanup();
    return 0;
}
