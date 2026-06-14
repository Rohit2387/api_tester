/**
 * cpp-postman-gui
 * Native desktop API client using Dear ImGui + OpenSSL
 */

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>

#include <string>
#include <vector>
#include <map>
#include <chrono>
#include <sstream>
#include <algorithm>
#include <cctype>

// ==================== OpenSSL + Socket HTTP Client ====================
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <errno.h>

struct HttpResponse {
    int status_code = 0;
    std::string status_text;
    std::map<std::string, std::string> headers;
    std::string body;
    long long time_ms = 0;
    bool success = false;
};

class HttpClient {
public:
    HttpResponse send(const std::string& method,
                      const std::string& url,
                      const std::map<std::string, std::string>& headers,
                      const std::string& body) 
    {
        HttpResponse resp;
        auto start = std::chrono::steady_clock::now();

        // Parse URL
        std::string scheme, host, path;
        int port = 80;
        parse_url(url, scheme, host, port, path);

        bool use_https = (scheme == "https");
        if (use_https && port == 80) port = 443;

        // Build request
        std::string target = path.empty() ? "/" : path;
        std::ostringstream raw_req;
        raw_req << method << " " << target << " HTTP/1.1\r\n";
        raw_req << "Host: " << host << "\r\n";
        raw_req << "User-Agent: cpp-postman-gui/1.0\r\n";
        raw_req << "Accept: */*\r\n";
        raw_req << "Connection: close\r\n";

        for (const auto& [k, v] : headers) {
            raw_req << k << ": " << v << "\r\n";
        }

        if (!body.empty()) {
            raw_req << "Content-Length: " << body.size() << "\r\n";
        }
        raw_req << "\r\n";
        if (!body.empty()) raw_req << body;

        std::string request_str = raw_req.str();

        // DNS + Connect
        struct addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;

        struct addrinfo* res = nullptr;
        if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &res) != 0) {
            resp.status_text = "DNS resolution failed";
            return resp;
        }

        int sock = -1;
        for (auto* p = res; p != nullptr; p = p->ai_next) {
            sock = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
            if (sock == -1) continue;
            if (connect(sock, p->ai_addr, p->ai_addrlen) == 0) break;
            close(sock);
            sock = -1;
        }
        freeaddrinfo(res);

        if (sock == -1) {
            resp.status_text = "Connection failed";
            return resp;
        }

        SSL_CTX* ctx = nullptr;
        SSL* ssl = nullptr;
        bool tls = false;

        if (use_https) {
            SSL_load_error_strings();
            OpenSSL_add_ssl_algorithms();

            ctx = SSL_CTX_new(TLS_client_method());
            ssl = SSL_new(ctx);
            SSL_set_fd(ssl, sock);
            SSL_set_tlsext_host_name(ssl, host.c_str());

            if (SSL_connect(ssl) != 1) {
                resp.status_text = "TLS handshake failed";
                SSL_free(ssl);
                SSL_CTX_free(ctx);
                close(sock);
                return resp;
            }
            tls = true;
        }

        // Send
        if (tls) {
            SSL_write(ssl, request_str.c_str(), request_str.size());
        } else {
            send(sock, request_str.c_str(), request_str.size(), 0);
        }

        // Receive
        std::string raw_response;
        char buffer[8192];
        while (true) {
            int n = tls ? SSL_read(ssl, buffer, sizeof(buffer)) : recv(sock, buffer, sizeof(buffer), 0);
            if (n > 0) {
                raw_response.append(buffer, n);
            } else {
                break;
            }
        }

        if (tls) {
            SSL_shutdown(ssl);
            SSL_free(ssl);
            SSL_CTX_free(ctx);
        }
        close(sock);

        auto end = std::chrono::steady_clock::now();
        resp.time_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

        // Very basic response parsing
        size_t pos = raw_response.find("\r\n\r\n");
        if (pos != std::string::npos) {
            std::string headers_part = raw_response.substr(0, pos);
            resp.body = raw_response.substr(pos + 4);

            // Parse status line
            size_t first_line_end = headers_part.find("\r\n");
            if (first_line_end != std::string::npos) {
                std::string status_line = headers_part.substr(0, first_line_end);
                std::istringstream iss(status_line);
                std::string http_ver;
                iss >> http_ver >> resp.status_code;
                std::getline(iss, resp.status_text);
            }
        } else {
            resp.body = raw_response;
        }

        resp.success = (resp.status_code >= 200 && resp.status_code < 400);
        return resp;
    }

private:
    void parse_url(const std::string& url, std::string& scheme, std::string& host, int& port, std::string& path) {
        scheme = "http";
        port = 80;
        path = "/";

        size_t pos = url.find("://");
        size_t start = 0;
        if (pos != std::string::npos) {
            scheme = url.substr(0, pos);
            start = pos + 3;
        }

        size_t slash = url.find('/', start);
        std::string host_port = (slash != std::string::npos) ? url.substr(start, slash - start) : url.substr(start);
        path = (slash != std::string::npos) ? url.substr(slash) : "/";

        size_t colon = host_port.find(':');
        if (colon != std::string::npos) {
            host = host_port.substr(0, colon);
            port = std::stoi(host_port.substr(colon + 1));
        } else {
            host = host_port;
            port = (scheme == "https") ? 443 : 80;
        }
    }
};

// ==================== ImGui Application ====================
static void glfw_error_callback(int error, const char* description) {
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

int main() {
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) return 1;

    const char* glsl_version = "#version 150";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

    GLFWwindow* window = glfwCreateWindow(1100, 700, "cpp-postman (Native GUI)", nullptr, nullptr);
    if (!window) return 1;

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    // State
    char url[512] = "https://jsonplaceholder.typicode.com/posts/1";
    char method[16] = "GET";
    char body[4096] = "";
    std::vector<std::pair<std::string, std::string>> headers = {
        {"Accept", "application/json"}
    };
    HttpResponse last_response;
    bool has_response = false;

    HttpClient client;

    // Main loop
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // Main Window
        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
        ImGui::Begin("cpp-postman", nullptr, 
                     ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);

        ImGui::Text("cpp-postman Native GUI | HTTPS Supported via OpenSSL");
        ImGui::Separator();

        // Request Section
        ImGui::Text("Request");
        ImGui::InputText("URL", url, IM_ARRAYSIZE(url));
        
        ImGui::Combo("Method", &method[0], "GET\0POST\0PUT\0PATCH\0DELETE\0HEAD\0OPTIONS\0");

        if (ImGui::Button("Send Request", ImVec2(200, 40))) {
            std::map<std::string, std::string> header_map;
            for (auto& h : headers) {
                if (!h.first.empty()) header_map[h.first] = h.second;
            }
            last_response = client.send(method, url, header_map, body);
            has_response = true;
        }

        ImGui::Separator();

        // Headers
        ImGui::Text("Headers");
        static int header_count = headers.size();
        for (size_t i = 0; i < headers.size(); i++) {
            char key_buf[128];
            char val_buf[256];
            strcpy(key_buf, headers[i].first.c_str());
            strcpy(val_buf, headers[i].second.c_str());

            ImGui::PushID((int)i);
            ImGui::InputText("Key", key_buf, IM_ARRAYSIZE(key_buf));
            ImGui::SameLine();
            ImGui::InputText("Value", val_buf, IM_ARRAYSIZE(val_buf));
            headers[i].first = key_buf;
            headers[i].second = val_buf;
            ImGui::PopID();
        }
        if (ImGui::Button("Add Header")) {
            headers.emplace_back("", "");
        }

        ImGui::Separator();

        // Body
        ImGui::Text("Body (JSON / Raw)");
        ImGui::InputTextMultiline("##body", body, IM_ARRAYSIZE(body), ImVec2(-FLT_MIN, 120));

        ImGui::Separator();

        // Response
        ImGui::Text("Response");
        if (has_response) {
            ImGui::Text("Status: %d %s | Time: %lld ms", 
                        last_response.status_code, 
                        last_response.status_text.c_str(),
                        last_response.time_ms);

            ImGui::Text("Body:");
            ImGui::BeginChild("ResponseBody", ImVec2(0, 300), true);
            ImGui::TextWrapped("%s", last_response.body.c_str());
            ImGui::EndChild();
        } else {
            ImGui::TextDisabled("Send a request to see the response here.");
        }

        ImGui::End();

        // Rendering
        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    // Cleanup
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}