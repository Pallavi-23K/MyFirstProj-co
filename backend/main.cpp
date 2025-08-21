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
// MySQL Connector/C++
#include "mysql_connection.h"
#include <cppconn/driver.h>
#include <cppconn/statement.h>
#include <cppconn/resultset.h>
#include <cppconn/prepared_statement.h>

#define PORT 8080

std::mutex user_mutex;

// MySQL globals
sql::Driver* driver;
sql::Connection* con;

void connect_db() {
    driver = get_driver_instance();
    // Connect to MySQL WITHOUT specifying schema
    con = driver->connect("tcp://127.0.0.1:3306", "root", "Pallavi23@");
}

void setupDatabase() {
    sql::Statement* stmt = con->createStatement();
    // Create the database if it doesn't exist
    stmt->execute("CREATE DATABASE IF NOT EXISTS hospitalapp");
    con->setSchema("hospitalapp");
    // Create the users table if it doesn't exist
    stmt->execute(
        "CREATE TABLE IF NOT EXISTS users ("
        "id INT AUTO_INCREMENT PRIMARY KEY, "
        "username VARCHAR(100) UNIQUE NOT NULL, "
        "password VARCHAR(255) NOT NULL, "
        "email VARCHAR(255) UNIQUE NOT NULL, "
        "mobilenumber VARCHAR(20))"
    );
    // Create the appointments table if it doesn't exist
    stmt->execute(
        "CREATE TABLE IF NOT EXISTS appointments ("
        "id INT AUTO_INCREMENT PRIMARY KEY, "
        "username VARCHAR(100) NOT NULL, "
        "department VARCHAR(100) NOT NULL, "
        "doctor VARCHAR(100) NOT NULL, "
        "date VARCHAR(20) NOT NULL, "
        "time VARCHAR(20) NOT NULL)"
    );
    con->commit();
    delete stmt;
}

struct User {
    std::string username;
    std::string password;
    std::string emailid;
    std::string mobilenumber;
};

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

struct Appointment {
    std::string username;
    std::string department;
    std::string doctor;
    std::string date;
    std::string time;
};

std::mutex appointment_mutex;
std::vector<Appointment> appointments;

void load_appointments() {
    std::ifstream fin("appointments.txt");
    if (!fin) return;
    std::string line;
    while (std::getline(fin, line)) {
        std::istringstream iss(line);
        Appointment a;
        std::getline(iss, a.username, ',');
        std::getline(iss, a.department, ',');
        std::getline(iss, a.doctor, ',');
        std::getline(iss, a.date, ',');
        std::getline(iss, a.time, ',');
        if (!a.username.empty()) appointments.push_back(a);
    }
}

void save_appointment(const Appointment& a) {
    std::ofstream fout("appointments.txt", std::ios::app);
    fout << a.username << "," << a.department << "," << a.doctor << "," << a.date << "," << a.time << "\n";
}

void save_all_appointments() {
    std::ofstream fout("appointments.txt", std::ios::trunc);
    for (const auto& a : appointments) {
        fout << a.username << "," << a.department << "," << a.doctor << "," << a.date << "," << a.time << "\n";
    }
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
            try {
                std::unique_ptr<sql::Statement> stmt(con->createStatement());
                std::unique_ptr<sql::ResultSet> res(stmt->executeQuery("SELECT email FROM users"));
                bool first = true;
                while (res->next()) {
                    if (!first) oss << ",";
                    oss << '\"' << res->getString("email") << '\"';
                    first = false;
                }
            } catch (sql::SQLException& e) {
                // If DB error, return empty array
            }
            oss << "]";
            std::string resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n" + oss.str();
            send(client_socket, resp.c_str(), resp.size(), 0);
        } else if (path.find("/api/my_appointments") == 0) {
            auto pos = path.find("username=");
            std::string username;
            if (pos != std::string::npos) {
                username = path.substr(pos + 9);
            }
            std::ostringstream oss;
            oss << "[";
            try {
                std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
                    "SELECT department, doctor, date, time FROM appointments WHERE username=?"
                ));
                pstmt->setString(1, username);
                std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
                bool first = true;
                while (res->next()) {
                    if (!first) oss << ",";
                    oss << "{\"department\":\"" << res->getString("department")
                        << "\",\"doctor\":\"" << res->getString("doctor")
                        << "\",\"date\":\"" << res->getString("date")
                        << "\",\"time\":\"" << res->getString("time") << "\"}";
                    first = false;
                }
            } catch (sql::SQLException& e) {
                // Return empty array on error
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
        if (path == "/api/book_appointment") {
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
            std::string department = get_val(body, "department");
            std::string doctor = get_val(body, "doctor");
            std::string date = get_val(body, "date");
            std::string time = get_val(body, "time");
            std::string resp;
            if (username.empty() || department.empty() || doctor.empty() || date.empty() || time.empty()) {
                resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
            } else {
                try {
                    std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
                        "INSERT INTO appointments (username, department, doctor, date, time) VALUES (?, ?, ?, ?, ?)"
                    ));
                    pstmt->setString(1, username);
                    pstmt->setString(2, department);
                    pstmt->setString(3, doctor);
                    pstmt->setString(4, date);
                    pstmt->setString(5, time);
                    pstmt->execute();
                    con->commit();
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"success\"}";
                } catch (sql::SQLException& e) {
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
                }
            }
            send(client_socket, resp.c_str(), resp.size(), 0);
        } else if (path == "/api/signup") {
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
            User u;
            u.username = get_val(body, "username");
            u.password = get_val(body, "password");
            u.emailid = get_val(body, "emailid");
            u.mobilenumber = get_val(body, "mobilenumber");
            std::string resp;
            if (u.username.empty() || u.password.empty() || u.emailid.empty() || u.mobilenumber.empty() || !is_valid_password(u.password)) {
                resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
            } else {
                try {
                    std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
                        "INSERT INTO users (username, password, email, mobilenumber) VALUES (?, ?, ?, ?)"
                    ));
                    pstmt->setString(1, u.username);
                    pstmt->setString(2, u.password);
                    pstmt->setString(3, u.emailid);
                    pstmt->setString(4, u.mobilenumber);
                    pstmt->execute();
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"success\"}";
                } catch (sql::SQLException& e) {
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
            try {
                std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
                    "SELECT * FROM users WHERE username=? AND password=?"
                ));
                pstmt->setString(1, username);
                pstmt->setString(2, password);
                std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
                if (res->next()) {
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"success\"}";
                } else {
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
                }
            } catch (sql::SQLException& e) {
                resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
            }
            send(client_socket, resp.c_str(), resp.size(), 0);
        } else if (path == "/api/forgot_username") {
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
            std::string emailid = get_val(body, "emailid");
            std::string resp;
            try {
                std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
                    "SELECT username FROM users WHERE email=?"
                ));
                pstmt->setString(1, emailid);
                std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
                if (res->next()) {
                    std::string username = res->getString("username");
                    std::cout << "[SIMULATED EMAIL] Username for " << emailid << ": " << username << std::endl;
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"success\"}";
                } else {
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
                }
            } catch (sql::SQLException& e) {
                resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
            }
            send(client_socket, resp.c_str(), resp.size(), 0);
        } else if (path == "/api/forgot_password") {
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
            std::string emailid = get_val(body, "emailid");
            std::string resp;
            try {
                std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
                    "SELECT password FROM users WHERE email=?"
                ));
                pstmt->setString(1, emailid);
                std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
                if (res->next()) {
                    std::string password = res->getString("password");
                    std::cout << "[SIMULATED EMAIL] Password for " << emailid << ": " << password << std::endl;
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"success\"}";
                } else {
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
                }
            } catch (sql::SQLException& e) {
                resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
            }
            send(client_socket, resp.c_str(), resp.size(), 0);
        } else if (path == "/api/reschedule_appointment") {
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
            std::string old_date = get_val(body, "old_date");
            std::string old_time = get_val(body, "old_time");
            std::string new_date = get_val(body, "new_date");
            std::string new_time = get_val(body, "new_time");
            std::string resp;
            try {
                std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
                    "UPDATE appointments SET date=?, time=? WHERE username=? AND date=? AND time=?"
                ));
                pstmt->setString(1, new_date);
                pstmt->setString(2, new_time);
                pstmt->setString(3, username);
                pstmt->setString(4, old_date);
                pstmt->setString(5, old_time);
                int affected = pstmt->executeUpdate();
                con->commit();
                if (affected > 0) {
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"success\"}";
                } else {
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
                }
            } catch (sql::SQLException& e) {
                resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
            }
            send(client_socket, resp.c_str(), resp.size(), 0);
        } else if (path == "/api/cancel_appointment") {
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
            std::string date = get_val(body, "date");
            std::string time = get_val(body, "time");
            std::string resp;
            try {
                std::unique_ptr<sql::PreparedStatement> pstmt(con->prepareStatement(
                    "DELETE FROM appointments WHERE username=? AND date=? AND time=?"
                ));
                pstmt->setString(1, username);
                pstmt->setString(2, date);
                pstmt->setString(3, time);
                int affected = pstmt->executeUpdate();
                con->commit();
                if (affected > 0) {
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"success\"}";
                } else {
                    resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
                }
            } catch (sql::SQLException& e) {
                resp = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n{\"status\":\"fail\"}";
            }
            send(client_socket, resp.c_str(), resp.size(), 0);
        }
    }
    closesocket(client_socket);
}

int main() {
    connect_db();
    setupDatabase();
    load_appointments();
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
