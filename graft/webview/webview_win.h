#ifndef GRAFT_WEBVIEW_WIN_H
#define GRAFT_WEBVIEW_WIN_H

#include <string>
#include <memory>
#include <functional>
#include <windows.h>

interface ICoreWebView2;
interface ICoreWebView2Controller;
interface ICoreWebView2Environment;

namespace graft {

void PostQuitMessage(int code);

class WebView {
public:
    using EventCallback = std::function<void(const std::string&, const std::string&)>;

    using MessageHandler = std::function<std::string(const std::string&)>;

    WebView(const std::string& title, int width, int height);
    ~WebView();

    bool initialize();
    void navigate(const std::string& url);
    void inject_script(const std::string& script);
    void emit_event(const std::string& name, const std::string& json);
    void set_webview_created_callback(std::function<void(ICoreWebView2*)> callback);
    void set_event_callback(EventCallback cb);
    void set_message_handler(MessageHandler handler);

    int run();

private:
    void setup_message_handler();

    std::string title_;
    int width_;
    int height_;
    HWND window_;
    ICoreWebView2* webview_;
    ICoreWebView2Controller* controller_;
    EventCallback event_callback_;
    MessageHandler message_handler_;
    std::function<void(ICoreWebView2*)> webview_created_callback_;
};

} // namespace graft
