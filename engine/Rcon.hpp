#pragma once
#include <string>
#include <vector>

namespace fl {
// Lightweight non-blocking POSIX TCP + Unix-domain-socket RCON server (Minecraft-style live control).
class RconServer {
public:
    ~RconServer();
    bool startTcp(int port);
    bool startUnix(const std::string &path);
    void stop();
    bool active() const { return tcpFd_ >= 0 || unixFd_ >= 0; }
    int tcpPort() const { return tcpPort_; }
    const std::string &unixPath() const { return unixPath_; }

    struct Request {
        int clientFd;
        std::string line;
    };
    void pollRequests(std::vector<Request> &out);
    void sendResponse(int clientFd, const std::string &response);

private:
    struct Client {
        int fd=-1;
        std::string buffer;
    };
    int tcpFd_=-1;
    int unixFd_=-1;
    int tcpPort_=0;
    std::string unixPath_;
    std::vector<Client> clients_;
    void acceptPending(int listenFd);
};
}
