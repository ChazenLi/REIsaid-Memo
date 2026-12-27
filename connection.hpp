#pragma once
#include "core.hpp"
constexpr UINT connectionMessage = WM_APP + 12;
unsigned checkId = 0;
W baseURL(W s) {
    s = trim(s);
    while (s.ends_with(L"/"))
        s.pop_back();
    if (s.ends_with(L"/chat/completions"))
        s.resize(s.size() - 17);
    if (!s.empty() && s.find(L"/", s.find(L"://") == W::npos ? 0 : s.find(L"://") + 3) == W::npos)
        s += L"/v1";
    return s;
}
W checkModels(const Config &c) {
    W url = baseURL(c.url) + L"/models";
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof parts;
    parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwUserNameLength = parts.dwPasswordLength =
        parts.dwExtraInfoLength = DWORD(-1);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts) || parts.dwUserNameLength || parts.dwPasswordLength ||
        parts.dwExtraInfoLength || c.key.find_first_of(L"\r\n") != W::npos)
        return L"请检查接口地址与密钥格式";
    W host(parts.lpszHostName, parts.dwHostNameLength), path(parts.lpszUrlPath, parts.dwUrlPathLength);
    bool tls = parts.nScheme == INTERNET_SCHEME_HTTPS;
    if (!tls && host != L"localhost" && host != L"127.0.0.1")
        return L"远程服务必须使用 HTTPS";
    Net session{WinHttpOpen(L"REIsaid/0.14.1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0)};
    if (!session.h)
        return L"无法初始化网络";
    WinHttpSetTimeouts(session.h, 4000, 6000, 6000, 12000);
    Net conn{WinHttpConnect(session.h, host.c_str(), parts.nPort, 0)};
    Net req{conn.h ? WinHttpOpenRequest(conn.h, L"GET", path.c_str(), nullptr, nullptr, nullptr,
                                        tls ? WINHTTP_FLAG_SECURE : 0)
                   : nullptr};
    DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if (!req.h || !WinHttpSetOption(req.h, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof policy))
        return L"连接初始化失败";
    W headers = c.key.empty() ? L"" : L"Authorization: Bearer " + c.key + L"\r\n";
    if (!WinHttpSendRequest(req.h, headers.c_str(), headers.size(), nullptr, 0, 0, 0) ||
        !WinHttpReceiveResponse(req.h, nullptr))
        return L"连接失败，请检查网络与证书";
    DWORD code = 0, n = sizeof code;
    WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &code, &n,
                        nullptr);
    if (code == 401 || code == 403)
        return L"认证失败，请检查密钥和权限";
    if (code == 404 || code == 405)
        return L"服务未提供模型列表，可尝试翻译";
    if (code != 200)
        return L"模型列表返回 HTTP " + to_wstring(code);
    char data[8192];
    string body;
    while (true) {
        if (!WinHttpReadData(req.h, data, sizeof data, &n))
            return L"读取模型列表失败";
        if (!n)
            break;
        body.append(data, n);
        if (body.size() > 2 * 1024 * 1024)
            return L"模型列表超出限制";
    }
    auto models = J::parse(body);
    if (!models.contains("data") || !models["data"].is_array())
        return L"无法识别模型列表";
    bool text = false, vision = false;
    for (const auto &m : models["data"]) {
        auto id = m.value("id", string{});
        if (id == utf(c.model))
            text = true;
        if (id == utf(c.vision.empty() ? c.model : c.vision))
            vision = true;
    }
    if (c.model.empty())
        return L"已连接，请填写模型名称";
    if (!text)
        return L"已连接，未列出文字模型";
    if (!vision)
        return L"已连接，未列出视觉模型";
    return L"已连接  ·  已找到配置的模型";
}
void ping(Config c) {
    c.apps.clear();
    auto id = ++checkId;
    SetDlgItemTextW(settings, 40, L"正在检查模型列表…");
    std::thread([id, c = std::move(c)] {
        W label;
        try {
            label = checkModels(c);
        } catch (...) {
            label = L"服务回复格式不兼容";
        }
        auto p = new W(std::move(label));
        if (!PostMessageW(settings, connectionMessage, id, (LPARAM)p))
            delete p;
    }).detach();
}
