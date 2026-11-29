
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include "server.h"
#include <vector>
#include <string>
#include <unordered_map>

class Server{
  struct GameSession {
    std::string gameId;
    std::string gameName;
    std::string hostId;
    std::string mapName;
    int maxPlayers;
    std::string gameVersion;
    bool isRunning;
    std players;
    std::unordered_map<SOCKET, int> players;
};

  const PORT_ID = 31109;
  private:
    int incremented_id = 0;
    SOCKET listenSocketUDP;
    SOCKET listenSocketTCP;
  public:
    bool broadcast(auto information, int transmission_type, int flag)const;
}
