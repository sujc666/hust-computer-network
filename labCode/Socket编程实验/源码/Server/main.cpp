#include <iostream>
#include <sstream>
#include <fstream>
#include <winsock2.h>
#include <thread>
#include <regex>
#include <WS2tcpip.h>
#include <map>
#include <algorithm>
#include <cctype>
#include <vector>
#include <atomic>
#include <chrono>
#include <iomanip>
#include <ctime>
#pragma comment(lib,"Ws2_32.lib")
using namespace std;

map<const string, string> ContentType = {
    {"html", "text/html; charset=utf-8"},
    {"htm", "text/html; charset=utf-8"},
    {"css", "text/css"},
    {"js", "application/javascript"},
    {"jpg", "image/jpeg"},
    {"jpeg", "image/jpeg"},
    {"png", "image/png"},
    {"ico", "image/vnd.microsoft.icon"},
    {"ttf", "font/ttf"},
    {"mp4", "video/mp4"},
    {"MP4", "video/mp4"}
};

static inline string toLower(string s) {
    transform(s.begin(), s.end(), s.begin(), [](unsigned char c){ return char(tolower(c)); });
    return s;
}

static inline string getExt(const string& path) {
    auto posQ = path.find('?');
    string p = (posQ == string::npos) ? path : path.substr(0, posQ);
    auto pos = p.find_last_of('.');
    if (pos == string::npos || pos == p.size() - 1) return "";
    return toLower(p.substr(pos + 1));
}

// 请求编号：便于关联同一次请求的日志
static atomic<unsigned long> g_req_seq{0};

// 简易时间戳
static inline string nowTs() {
    using namespace chrono;
    auto tp = system_clock::now();
    time_t tt = system_clock::to_time_t(tp);
    tm tmv{};
    localtime_s(&tmv, &tt);
    stringstream ss;
    ss << put_time(&tmv, "%H:%M:%S");
    return ss.str();
}

void serverClient(SOCKET sessionSocket, string file_path, unsigned long reqId);//会话函数
vector<string> split(const string& str, const string& delim);//字符分割函数


int main(void) {
    // IP、端口号、文件路径
    string ip = "127.0.0.1";
    int port = 8080;
    string file_path; // 不提供硬编码默认路径，强制从配置读取

    // 配置IP、端口号、文件路径
    fstream f("config.txt", ios::in);
    if (f) {
        f >> ip >> port >> file_path;
    }
    if (file_path.empty()) {
        cerr << "[" << nowTs() << "] [BOOT 启动] Web 根目录未配置，请提供 config.txt: <ip> <port> <webroot>" << endl;
        return 0;
    }
    cout << "[" << nowTs() << "] [BOOT 启动] 监听 " << ip << ":" << port << " | 根目录=" << file_path << endl;

    // 初始化
    WSADATA wsaData;
    int re = WSAStartup(0x0202, &wsaData);

    if (re) {
        cout << "[" << nowTs() << "] [ERR 错误] WSAStartup 初始化失败" << endl;
        return 0;
    }
    cout << "[" << nowTs() << "] [INFO 信息] WSAStartup 成功" << endl;

    if (wsaData.wVersion != 0x0202) {
        cout << "[" << nowTs() << "] [ERR 错误] Winsock 版本错误" << endl;
        WSACleanup();//终止Winsock 2 DLL（Ws2_32.dll）的使用
        return 0;
    }
    cout << "[" << nowTs() << "] [INFO 信息] Winsock 版本正常" << endl;
    
    // 创建一个监听socket
    SOCKET tcpSocket;
    tcpSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (tcpSocket == INVALID_SOCKET) {
        cout << "[" << nowTs() << "] [ERR 错误] 套接字创建失败" << endl;
        return 0;
    }
    cout << "[" << nowTs() << "] [INFO 信息] 套接字创建成功" << endl;

    // 允许地址复用
    BOOL opt = TRUE;
    setsockopt(tcpSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    // bind 绑定监听socket
    sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, ip.c_str(), &addr.sin_addr);
    if (bind(tcpSocket, (LPSOCKADDR)&addr, sizeof(addr)) == SOCKET_ERROR) {
        int err = WSAGetLastError();
        cout << "[" << nowTs() << "] [ERR 错误] 绑定失败 code=" << err << endl;
        return 0;
    }

    // 监听socket，等待客户机的连接请求
    re = listen(tcpSocket, 100); // 最多接收100个连接
    if (re == SOCKET_ERROR) {
        cout << "[" << nowTs() << "] [ERR 错误] 监听失败" << endl;
        return 0;
    }
    cout << "[" << nowTs() << "] [INFO 信息] 监听就绪 (backlog=100)" << endl;

    // accept 接收客户机请求，连接并生成会话socket
    while (true) {
        // 创建会话socket
        int addrLen = sizeof(sockaddr_in);
        sockaddr_in clientAddr{};
        SOCKET sessionSocket = accept(tcpSocket, (sockaddr*)&clientAddr, &addrLen);

        if (sessionSocket == INVALID_SOCKET) {
            int sockError = WSAGetLastError();//得到错误号
            cout << "[" << nowTs() << "] [ERR 错误] 接收连接失败 code=" << sockError << endl;
            return 0;
        }
        else {
            char ipstr[INET_ADDRSTRLEN] = {0};
            inet_ntop(AF_INET, &clientAddr.sin_addr, ipstr, sizeof(ipstr));
            unsigned long reqId = ++g_req_seq;
            cout << "\n==================== [REQ #" << reqId << "] " << nowTs() << " ====================" << endl;
            cout << "[ACPT 接入] 远端=" << ipstr << ":" << ntohs(clientAddr.sin_port) << endl;
            thread sessionThread(serverClient, sessionSocket, file_path, reqId);//创建一个新的线程处理客户请求
            sessionThread.detach();
        }
    }
    return 0;
}

void serverClient(SOCKET sessionSocket, string file_path, unsigned long reqId) {//进行会话的函数
    // 读取请求首部（直到 CRLFCRLF 或最大上限）
    const size_t MAX_HEADER = 16 * 1024;
    string origin_str;
    origin_str.reserve(2048);
    char chunk[2048];
    while (origin_str.find("\r\n\r\n") == string::npos && origin_str.size() < MAX_HEADER) {
        int n = recv(sessionSocket, chunk, sizeof(chunk), 0);
        if (n == SOCKET_ERROR) {
            int e = WSAGetLastError();
            cout << "[ERR 错误] [#" << reqId << "] 接收失败 code=" << e << endl;
            closesocket(sessionSocket);
            cout << "==================== [END #" << reqId << "] ====================\n";
            return;
        }
        if (n == 0) break; // 连接关闭
        origin_str.append(chunk, chunk + n);
        if (n < (int)sizeof(chunk)) break; // 本次已无更多数据
    }

    auto send_response = [&](const string& statusLine, const string& content_type, const char* data, size_t len) {
        stringstream re_msg;
        re_msg << statusLine << "\r\n"
               << "Connection: close\r\n"
               << "Server: Macyrate\r\n"
               << "Content-Length: " << len << "\r\n";
        if (!content_type.empty()) {
            re_msg << "Content-Type: " << content_type << "\r\n";
        }
        re_msg << "\r\n";
        string head = re_msg.str();
        send(sessionSocket, head.c_str(), (int)head.size(), 0);
        const char* cur = data;
        size_t left = len;
        while (left > 0) {
            int chunk = (int)min(left, (size_t)524288);
            int sent = send(sessionSocket, cur, chunk, 0);
            if (sent <= 0) break;
            cur += sent;
            left -= sent;
        }
    };

    const string STATUS_200 = "HTTP/1.1 200 OK";
    const string STATUS_400 = "HTTP/1.1 400 Bad Request";
    const string STATUS_404 = "HTTP/1.1 404 Not Found";
    const string STATUS_500 = "HTTP/1.1 500 Internal Server Error";

    if (origin_str.empty()) {
        cout << "[ERR 错误] [#" << reqId << "] 空请求" << endl;
        string msg = "Bad request";
        send_response(STATUS_400, "text/plain; charset=utf-8", msg.c_str(), msg.size());
        closesocket(sessionSocket);
        cout << "==================== [END #" << reqId << "] ====================\n";
        return;
    }

    // 统一：每次都打印完整首部
    cout << "[HDR 首部] [#" << reqId << "]\n" << origin_str << endl;

    // 解析请求首行
    smatch str_match;//正则表达式结果文本
    regex regulation("([A-Za-z]+) +(.*) +(HTTP/[0-9][.][0-9])");
    int match_num = regex_search(origin_str, str_match, regulation);
    if (match_num == 0) {
        cout << "[ERR 错误] [#" << reqId << "] 请求行非法" << endl;
        string msg = "Bad request";
        send_response(STATUS_400, "text/plain; charset=utf-8", msg.c_str(), msg.size());
        closesocket(sessionSocket);
        cout << "==================== [END #" << reqId << "] ====================\n";
        return;
    }

    // 匹配成功，分离出 GET、url、http_version
    string msg_get = str_match[1];
    string msg_url = str_match[2];
    // 去掉查询串
    auto qpos = msg_url.find('?');
    if (qpos != string::npos) msg_url = msg_url.substr(0, qpos);
    // 默认首页：/ 或以 / 结尾，映射到 /test.html
    if (msg_url == "/" || (!msg_url.empty() && msg_url.back() == '/')) {
        msg_url += (msg_url.back() == '/' ? "test.html" : "/test.html");
    }

    string path = file_path + msg_url; // 直接拼接（msg_url 以 / 开头）
    ifstream f(path, ios::binary);
    string statusLine = STATUS_200;

    if (!f) {
        // 没有找到文件，尝试返回 404.html
        cout << "[RES 结果] [#" << reqId << "] 404 Not Found 未找到 路径=" << msg_url << endl;
        statusLine = STATUS_404;
        string notFoundPath = file_path + "/404.html";
        f.clear();
        f.open(notFoundPath, ios::binary);
        if (!f) {
            // 没有 404.html，回退到内置提示
            const char* msg = "<html><body><h1>404 Not Found !!!</h1></body></html>";
            send_response(STATUS_404, "text/html; charset=utf-8", msg, strlen(msg));
            closesocket(sessionSocket);
            cout << "==================== [END #" << reqId << "] ====================\n";
            return;
        }
    }

    // 若成功打开文件（正常文件或404页面）则发送
    filebuf* tmp = f.rdbuf();
    streamsize size = tmp->pubseekoff(0, f.end, f.in);
    tmp->pubseekpos(0, f.in);
    if (size <= 0) {
        cout << "[ERR 错误] [#" << reqId << "] 读取文件失败 路径=" << msg_url << endl;
        const char* msg = "Internal Server Error";
        send_response(STATUS_500, "text/plain; charset=utf-8", msg, strlen(msg));
        f.close();
        closesocket(sessionSocket);
        cout << "==================== [END #" << reqId << "] ====================\n";
        return;
    }

    string suffix = getExt(msg_url);
    string content_type = ContentType.count(suffix) ? ContentType[suffix] : string("application/octet-stream");

    // 读入并发送
    vector<char> buffer((size_t)size);
    tmp->sgetn(buffer.data(), size);
    f.close();

    // 结果摘要
    cout << "[RES 结果] [#" << reqId << "] 200 OK 成功 路径=" << msg_url
         << " 字节=" << (long long)size << " 类型=\"" << content_type << "\"" << endl;

    send_response(statusLine, content_type, buffer.data(), (size_t)size);

    closesocket(sessionSocket);
    cout << "==================== [END #" << reqId << "] ====================\n";
    return;
}

vector<string> split(const string& str, const string& delim) {//将分割后的字符串存储在vector中
    vector<string> res;
    if (str == "") {
        return res;
    }
    string strs = str + delim;//扩展字符串以方便检索最后一个分割出的字符串
    int pos;
    int size = (int)strs.size();//扩展字符串的长度

    for (int i = 0; i < size; i++) {
        pos = (int)strs.find(delim, (size_t)i); //pos为分隔符第一次出现的位置，从i到pos之前的字符串是分隔出来的字符串
        if (pos < size) { //如果查找到，如果没有查找到分隔符，pos为string::npos
            string s = strs.substr((size_t)i, (size_t)(pos - i));//从i开始长度为pos-i的子字符串
            if (s == "") {
                continue;
            }
            res.push_back(s);//两个连续空格之间切割出的字符串为空字符串，这里没有判断s是否为空，所以最后的结果中有空字符的输出，
            i = pos + (int)delim.size() - 1;
        }
    }
    return res;
}