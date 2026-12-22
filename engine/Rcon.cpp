#include "Rcon.hpp"
#if !defined(__EMSCRIPTEN__) && !defined(_WIN32)
#include <arpa/inet.h>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

namespace fl {
namespace {
void setNonBlocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}
}

RconServer::~RconServer() { stop(); }

bool RconServer::startTcp(int port) {
    if (port <= 0) return false;
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return false;
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(uint16_t(port));
    if (bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0 || listen(fd, 8) != 0) {
        close(fd);
        return false;
    }
    setNonBlocking(fd);
    tcpFd_ = fd;
    tcpPort_ = port;
    std::fprintf(stderr, "[combate] RCON TCP listening on 127.0.0.1:%d\n", port);
    return true;
}

bool RconServer::startUnix(const std::string &path) {
    if (path.empty()) return false;
    unlink(path.c_str());
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return false;
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    if (path.size() >= sizeof(addr.sun_path)) {
        close(fd);
        return false;
    }
    std::strncpy(addr.sun_path, path.c_str(), sizeof(addr.sun_path) - 1);
    if (bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0 || listen(fd, 8) != 0) {
        close(fd);
        return false;
    }
    setNonBlocking(fd);
    unixFd_ = fd;
    unixPath_ = path;
    std::fprintf(stderr, "[combate] RCON Unix socket listening on %s\n", path.c_str());
    return true;
}

void RconServer::stop() {
    for (auto &c : clients_) {
        if (c.fd >= 0) close(c.fd);
    }
    clients_.clear();
    if (tcpFd_ >= 0) { close(tcpFd_); tcpFd_ = -1; tcpPort_ = 0; }
    if (unixFd_ >= 0) {
        close(unixFd_);
        unixFd_ = -1;
        if (!unixPath_.empty()) unlink(unixPath_.c_str());
        unixPath_.clear();
    }
}

void RconServer::acceptPending(int listenFd) {
    if (listenFd < 0) return;
    while (true) {
        int cfd = accept(listenFd, nullptr, nullptr);
        if (cfd < 0) break;
        setNonBlocking(cfd);
#ifdef SO_NOSIGPIPE
        int one = 1;
        setsockopt(cfd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
        clients_.push_back({cfd, {}});
    }
}

void RconServer::pollRequests(std::vector<Request> &out) {
    out.clear();
    acceptPending(tcpFd_);
    acceptPending(unixFd_);
    if (clients_.empty()) return;
    std::vector<pollfd> pfds(clients_.size());
    for (size_t i = 0; i < clients_.size(); ++i) {
        pfds[i] = {clients_[i].fd, POLLIN, 0};
    }
    if (poll(pfds.data(), pfds.size(), 0) <= 0) return;
    for (size_t i = 0; i < clients_.size();) {
        if (!(pfds[i].revents & (POLLIN | POLLHUP | POLLERR))) {
            ++i;
            continue;
        }
        char buf[1024];
        bool closed = false;
        while (true) {
            ssize_t n = recv(clients_[i].fd, buf, sizeof(buf), 0);
            if (n > 0) {
                clients_[i].buffer.append(buf, size_t(n));
            } else if (n == 0) {
                closed = true;
                break;
            } else {
                if (errno != EAGAIN && errno != EWOULDBLOCK) closed = true;
                break;
            }
        }
        auto &b = clients_[i].buffer;
        size_t nl = 0;
        while ((nl = b.find('\n')) != std::string::npos) {
            std::string line = b.substr(0, nl);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            b.erase(0, nl + 1);
            if (!line.empty()) out.push_back({clients_[i].fd, std::move(line)});
        }
        if (closed) {
            close(clients_[i].fd);
            clients_.erase(clients_.begin() + ptrdiff_t(i));
            pfds.erase(pfds.begin() + ptrdiff_t(i));
        } else {
            ++i;
        }
    }
}

void RconServer::sendResponse(int clientFd, const std::string &response) {
    if (clientFd < 0) return;
    std::string payload = response + "\n";
    const char *ptr = payload.data();
    size_t rem = payload.size();
    while (rem > 0) {
        ssize_t n = send(clientFd, ptr, rem, MSG_NOSIGNAL);
        if (n <= 0) break;
        ptr += n;
        rem -= size_t(n);
    }
}
}
#else
namespace fl {
RconServer::~RconServer() {}
bool RconServer::startTcp(int) { return false; }
bool RconServer::startUnix(const std::string &) { return false; }
void RconServer::stop() {}
void RconServer::pollRequests(std::vector<Request> &) {}
void RconServer::sendResponse(int, const std::string &) {}
}
#endif
