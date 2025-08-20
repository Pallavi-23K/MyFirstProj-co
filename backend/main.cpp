#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <winsock2.h>
#pragma comment(lib, "ws2_32.lib")

#define PORT 8080

std::string get_mime_type(const std::string& path) {
    if (path.find(".html") != std::string::npos) return "text/html";
    if (path.find(".css") != std::string::npos) return "text/css";
    if (path.find(".js") != std::string::npos) return "application/javascript";
    return "text/plain";
}

std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return "";
    std::ostringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

void handle_client(SOCKET client_socket) {
    char buffer[4096];
    int bytesReceived = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
    if (bytesReceived <= 0) {
        closesocket(client_socket);
        return;
    }
    buffer[bytesReceived] = '\0';
    std::string request(buffer);

    std::istringstream req_stream(request);
    std::string method, path, version;
    req_stream >> method >> path >> version;

    if (path == "/") path = "/index.html";
   // std::string file_path = "../frontend" + path;
    std::string file_path = "frontend" + path;

    if (method == "GET") {
        std::string content = read_file(file_path);
        if (content.empty()) {
            std::string not_found = "HTTP/1.1 404 Not Found\r\nContent-Type: text/plain\r\n\r\n404 Not Found";
            send(client_socket, not_found.c_str(), not_found.size(), 0);
        } else {
            std::string mime = get_mime_type(file_path);
            std::ostringstream response;
            response << "HTTP/1.1 200 OK\r\nContent-Type: " << mime << "\r\nContent-Length: " << content.size() << "\r\n\r\n" << content;
            std::string resp_str = response.str();
            send(client_socket, resp_str.c_str(), resp_str.size(), 0);
        }
    } else if (method == "POST") {
        if (path == "/api/login" || path == "/api/signup") {
            std::string resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"success\"}";
            send(client_socket, resp.c_str(), resp.size(), 0);
        }
    }
    closesocket(client_socket);
}

int main() {
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2,2), &wsaData);

    SOCKET server_socket = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    bind(server_socket, (sockaddr*)&server_addr, sizeof(server_addr));
    listen(server_socket, SOMAXCONN);

    std::cout << "Server running on http://localhost:" << PORT << std::endl;

    while (true) {
        SOCKET client_socket = accept(server_socket, NULL, NULL);
        std::thread(handle_client, client_socket).detach();
    }

    closesocket(server_socket);
    WSACleanup();
    return 0;
}
