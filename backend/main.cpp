#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include <mutex>
#include <algorithm>
#include <winsock2.h>
#pragma comment(lib, "ws2_32.lib")

#define PORT 8080

std::mutex user_mutex;

struct User {
    std::string username;
    std::string password;
    std::string emailid;
    std::string mobilenumber;
};

std::vector<User> users;

void load_users() {
    std::ifstream fin("users.txt");
    if (!fin) return;
    std::string line;
    while (std::getline(fin, line)) {
        std::istringstream iss(line);
        User u;
        std::getline(iss, u.username, ',');
        std::getline(iss, u.password, ',');
        std::getline(iss, u.emailid, ',');
        std::getline(iss, u.mobilenumber, ',');
        if (!u.username.empty()) users.push_back(u);
    }
}

void save_user(const User& u) {
    std::ofstream fout("users.txt", std::ios::app);
    fout << u.username << "," << u.password << "," << u.emailid << "," << u.mobilenumber << "\n";
}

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

bool is_valid_password(const std::string& password) {
    if (password.length() < 8) return false;
    bool has_alpha = false, has_digit = false, has_special = false;
    for (char c : password) {
        if (std::isalpha(c)) has_alpha = true;
        else if (std::isdigit(c)) has_digit = true;
        else if (std::ispunct(c)) has_special = true;
    }
    return has_alpha && has_digit && has_special;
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
    std::string file_path = "frontend" + path;

    if (method == "GET") {
        if (path == "/api/emails") {
            std::ostringstream oss;
            oss << "[";
            {
                std::lock_guard<std::mutex> lock(user_mutex);
                for (size_t i = 0; i < users.size(); ++i) {
                    oss << '\"' << users[i].emailid << '\"';
                    if (i + 1 < users.size()) oss << ",";
                }
            }
            oss << "]";
            std::string resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n" + oss.str();
            send(client_socket, resp.c_str(), resp.size(), 0);
        } else {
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
        }
    } else if (method == "POST") {
        if (path == "/api/signup") {
            std::string body = request.substr(request.find("\r\n\r\n") + 4);
            // crude JSON parse
            auto get_val = [](const std::string& body, const std::string& key) {
                auto pos = body.find('"' + key + '"');
                if (pos == std::string::npos) return std::string("");
                pos = body.find(':', pos);
                if (pos == std::string::npos) return std::string("");
                pos = body.find_first_of("\"", pos);
                if (pos == std::string::npos) return std::string("");
                auto end = body.find('"', pos + 1);
                if (end == std::string::npos) return std::string("");
                return body.substr(pos + 1, end - pos - 1);
            };
            User u;
            u.username = get_val(body, "username");
            u.password = get_val(body, "password");
            u.emailid = get_val(body, "emailid");
            u.mobilenumber = get_val(body, "mobilenumber");
            std::string resp;
            if (u.username.empty() || u.password.empty() || u.emailid.empty() || u.mobilenumber.empty() || !is_valid_password(u.password)) {
                resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
            } else {
                std::lock_guard<std::mutex> lock(user_mutex);
                auto it = std::find_if(users.begin(), users.end(), [&](const User& user){ return user.username == u.username; });
                if (it == users.end()) {
                    users.push_back(u);
                    save_user(u);
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"success\"}";
                } else {
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
                }
            }
            send(client_socket, resp.c_str(), resp.size(), 0);
        } else if (path == "/api/login") {
            std::string body = request.substr(request.find("\r\n\r\n") + 4);
            auto get_val = [](const std::string& body, const std::string& key) {
                auto pos = body.find('"' + key + '"');
                if (pos == std::string::npos) return std::string("");
                pos = body.find(':', pos);
                if (pos == std::string::npos) return std::string("");
                pos = body.find_first_of("\"", pos);
                if (pos == std::string::npos) return std::string("");
                auto end = body.find('"', pos + 1);
                if (end == std::string::npos) return std::string("");
                return body.substr(pos + 1, end - pos - 1);
            };
            std::string username = get_val(body, "username");
            std::string password = get_val(body, "password");
            std::string resp;
            {
                std::lock_guard<std::mutex> lock(user_mutex);
                auto it = std::find_if(users.begin(), users.end(), [&](const User& user){ return user.username == username && user.password == password; });
                if (it != users.end()) {
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"success\"}";
                } else {
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
                }
            }
            send(client_socket, resp.c_str(), resp.size(), 0);
        }
    }
    closesocket(client_socket);
}

int main() {
    load_users();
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
