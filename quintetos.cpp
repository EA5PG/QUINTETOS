// Quintetos FEB -> vMix (GT Title) por TCP
// Lee la web de un partido de la FEB, extrae el quinteto inicial (columna I = '*')
// y lo envia a un titulo GT de vMix mediante la API TCP (puerto 8099).
//
// Compilar: build.bat  (MSVC Build Tools)

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <commctrl.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <string>
#include <vector>
#include <cstdio>
#include "version.h"

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "uxtheme.lib")

typedef std::wstring ws;
typedef std::string  s8;

// ---------------------------------------------------------------- utilidades
static s8 toUtf8(const ws& w) {
    if (w.empty()) return s8();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    s8 r(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &r[0], n, nullptr, nullptr);
    return r;
}
static ws fromUtf8(const s8& s) {
    if (s.empty()) return ws();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    ws r(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &r[0], n);
    return r;
}
static ws trim(const ws& s) {
    size_t a = 0, b = s.size();
    while (a < b && iswspace(s[a])) a++;
    while (b > a && iswspace(s[b - 1])) b--;
    return s.substr(a, b - a);
}
static ws upper(ws s) { CharUpperBuffW(&s[0], (DWORD)s.size()); return s; }

// ------------------------------------------------------------------ modelo
struct Jugador { ws dorsal, nombre; };  // nombre tal cual: "APELLIDO, NOMBRE"
struct Equipo  { ws nombre; std::vector<Jugador> quinteto; };
struct Partido { Equipo local, visitante; };

// -------------------------------------------------------------- descarga web
static bool descargar(const ws& url, s8& out, ws& err) {
    URL_COMPONENTSW uc = {};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {}, path[2048] = {};
    uc.lpszHostName = host; uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path;  uc.dwUrlPathLength = 2047;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) { err = L"URL no valida"; return false; }

    HINTERNET s = WinHttpOpen(L"Mozilla/5.0 QuintetosVMix/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) { err = L"WinHttpOpen fallo"; return false; }
    WinHttpSetTimeouts(s, 8000, 8000, 10000, 15000);
    HINTERNET c = WinHttpConnect(s, host, uc.nPort, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path, nullptr, WINHTTP_NO_REFERER,
                         WINHTTP_DEFAULT_ACCEPT_TYPES,
                         uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    bool ok = false;
    if (r && WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(r, nullptr)) {
        DWORD code = 0, sz = sizeof(code);
        WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &code, &sz, WINHTTP_NO_HEADER_INDEX);
        if (code != 200) {
            err = L"La web respondio HTTP " + std::to_wstring(code);
        } else {
            DWORD avail = 0;
            out.clear();
            while (WinHttpQueryDataAvailable(r, &avail) && avail) {
                std::string buf(avail, 0);
                DWORD rd = 0;
                if (!WinHttpReadData(r, &buf[0], avail, &rd)) break;
                out.append(buf, 0, rd);
            }
            ok = !out.empty();
            if (!ok) err = L"Respuesta vacia";
        }
    } else {
        err = L"No se pudo conectar (error " + std::to_wstring(GetLastError()) + L")";
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    return ok;
}

// ---------------------------------------------------------------- parseo HTML
static ws decodeEntities(const ws& s) {
    ws r;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == L'&') {
            size_t e = s.find(L';', i);
            if (e != ws::npos && e - i <= 10) {
                ws ent = s.substr(i + 1, e - i - 1);
                wchar_t ch = 0;
                if (ent == L"amp") ch = L'&';
                else if (ent == L"lt") ch = L'<';
                else if (ent == L"gt") ch = L'>';
                else if (ent == L"quot") ch = L'"';
                else if (ent == L"apos") ch = L'\'';
                else if (ent == L"nbsp") ch = L' ';
                else if (ent.size() > 1 && ent[0] == L'#') {
                    long v = (ent[1] == L'x' || ent[1] == L'X') ? wcstol(ent.c_str() + 2, nullptr, 16)
                                                                 : wcstol(ent.c_str() + 1, nullptr, 10);
                    if (v > 0 && v < 0x10000) ch = (wchar_t)v;
                }
                if (ch) { r += ch; i = e; continue; }
            }
        }
        r += s[i];
    }
    return r;
}
static ws stripTags(const ws& s) {
    ws r; bool in = false;
    for (wchar_t c : s) {
        if (c == L'<') in = true;
        else if (c == L'>') in = false;
        else if (!in) r += c;
    }
    return trim(decodeEntities(r));
}
static ws lower(ws s) { CharLowerBuffW(&s[0], (DWORD)s.size()); return s; }

// Contenido de la primera <td class="...cls..."> dentro de [from,to) de la fila
static bool celda(const ws& lo, const ws& orig, size_t from, size_t to, const ws& cls, ws& out) {
    size_t p = from;
    while (true) {
        p = lo.find(L"<td", p);
        if (p == ws::npos || p >= to) return false;
        size_t gt = lo.find(L'>', p);
        if (gt == ws::npos || gt >= to) return false;
        ws tag = lo.substr(p, gt - p);
        if (tag.find(L"class=\"" + cls) != ws::npos) {
            size_t end = lo.find(L"</td>", gt);
            if (end == ws::npos || end > to) end = to;
            out = stripTags(orig.substr(gt + 1, end - gt - 1));
            return true;
        }
        p = gt;
    }
}

static bool parsear(const s8& html8, Partido& m, ws& err) {
    ws html = fromUtf8(html8);
    ws lo = lower(html);

    // nombres de equipo (cabecera de la pagina)
    auto spanNombre = [&](const wchar_t* id) -> ws {
        size_t p = lo.find(id);
        if (p == ws::npos) return L"";
        size_t gt = lo.find(L'>', p);
        size_t end = lo.find(L"</span>", gt);
        return stripTags(html.substr(gt + 1, end - gt - 1));
    };
    m.local.nombre = spanNombre(L"equipolocalnombre");
    m.visitante.nombre = spanNombre(L"equipovisitantenombre");

    // tablas de estadisticas: tras cada <h1 class="titulo-modulo"> hay una <table>
    size_t pos = 0;
    int idx = 0;
    while (idx < 2) {
        size_t h = lo.find(L"titulo-modulo", pos);
        if (h == ws::npos) break;
        size_t hgt = lo.find(L'>', h);
        size_t hend = lo.find(L"</h1>", hgt);
        ws titulo = stripTags(html.substr(hgt + 1, hend - hgt - 1));
        size_t t0 = lo.find(L"<table", hend);
        size_t t1 = lo.find(L"</table>", t0);
        if (t0 == ws::npos || t1 == ws::npos) break;
        // solo cuenta si la tabla tiene columna 'inicial'
        if (lo.find(L"class=\"inicial", t0) == ws::npos || lo.find(L"class=\"inicial", t0) > t1) { pos = hend; continue; }

        Equipo& eq = (idx == 0) ? m.local : m.visitante;
        if (eq.nombre.empty()) eq.nombre = titulo;
        eq.quinteto.clear();

        size_t p = t0;
        while (true) {
            size_t tr = lo.find(L"<tr", p);
            if (tr == ws::npos || tr >= t1) break;
            size_t tre = lo.find(L"</tr>", tr);
            if (tre == ws::npos || tre > t1) tre = t1;
            ws ini, dor, nom;
            if (celda(lo, html, tr, tre, L"inicial", ini) && ini.find(L'*') != ws::npos &&
                celda(lo, html, tr, tre, L"dorsal", dor) &&
                celda(lo, html, tr, tre, L"nombre", nom)) {
                eq.quinteto.push_back({ dor, nom });
            }
            p = tre;
        }
        idx++;
        pos = t1;
    }
    if (idx < 2) { err = L"No se encontraron las dos tablas de jugadores (el partido aun no tiene acta?)"; return false; }
    return true;
}

// ------------------------------------------------------------- formato texto
enum Fmt { F_APELLIDO = 0, F_NOMBRE_APELLIDO = 1, F_TAL_CUAL = 2 };

static ws formatoNombre(const ws& n, int f) {
    if (f == F_TAL_CUAL) return n;
    size_t c = n.find(L',');
    if (c == ws::npos) return n;
    ws ape = trim(n.substr(0, c)), nom = trim(n.substr(c + 1));
    if (f == F_APELLIDO) return ape;
    return nom.empty() ? ape : nom + L" " + ape;
}
// local: "12 - NOMBRE"   visitante: "NOMBRE - 12"
static ws lineas(const Equipo& e, bool local, int f) {
    ws r;
    for (size_t i = 0; i < e.quinteto.size(); i++) {
        if (i) r += L"\r\n";
        ws n = formatoNombre(e.quinteto[i].nombre, f);
        r += local ? e.quinteto[i].dorsal + L" - " + n : n + L" - " + e.quinteto[i].dorsal;
    }
    return r;
}

// ------------------------------------------------------------------- vMix TCP
static s8 urlEnc(const ws& w) {
    s8 u = toUtf8(w), r;
    char b[4];
    for (unsigned char c : u) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') r += (char)c;
        else { sprintf_s(b, "%%%02X", c); r += b; }
    }
    return r;
}

struct VmixConn {
    SOCKET s = INVALID_SOCKET;
    bool open(const ws& host, int port, ws& err) {
        WSADATA w; WSAStartup(MAKEWORD(2, 2), &w);
        addrinfoW hints = {}, *res = nullptr;
        hints.ai_family = AF_UNSPEC; hints.ai_socktype = SOCK_STREAM;
        if (GetAddrInfoW(host.c_str(), std::to_wstring(port).c_str(), &hints, &res) != 0) { err = L"Host vMix no resuelto"; return false; }
        for (addrinfoW* a = res; a; a = a->ai_next) {
            s = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
            if (s == INVALID_SOCKET) continue;
            DWORD to = 3000;
            setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char*)&to, sizeof(to));
            setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (char*)&to, sizeof(to));
            if (connect(s, a->ai_addr, (int)a->ai_addrlen) == 0) break;
            closesocket(s); s = INVALID_SOCKET;
        }
        FreeAddrInfoW(res);
        if (s == INVALID_SOCKET) { err = L"No se pudo conectar a vMix " + host + L":" + std::to_wstring(port) + L" (TCP API activada?)"; return false; }
        // vMix saluda al conectar ("VERSION OK x.x.x.x\r\n"): hay que consumirlo para no confundirlo con la respuesta a un comando
        DWORD to = 800;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char*)&to, sizeof(to));
        s8 g; char c;
        while (g.size() < 256 && recv(s, &c, 1, 0) == 1) { g += c; if (c == '\n') break; }
        to = 5000;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char*)&to, sizeof(to));
        return true;
    }
    // envia una linea y devuelve la respuesta de vMix ("FUNCTION OK ..." / "FUNCTION ER ...")
    ws cmd(const s8& line) {
        s8 l = line + "\r\n";
        if (send(s, l.c_str(), (int)l.size(), 0) == SOCKET_ERROR) return L"ERROR envio";
        s8 resp; char b[512];
        while (true) {
            int n = recv(s, b, sizeof(b), 0);
            if (n <= 0) break;
            resp.append(b, n);
            if (resp.find("\r\n") != s8::npos) break;
        }
        while (!resp.empty() && (resp.back() == '\r' || resp.back() == '\n')) resp.pop_back();
        return fromUtf8(resp);
    }
    // pide el estado completo del proyecto: "XML\r\n" -> "XML <n>\r\n" + n bytes
    bool xml(s8& out) {
        if (send(s, "XML\r\n", 5, 0) == SOCKET_ERROR) return false;
        s8 buf; char b[8192];
        size_t hdrEnd = s8::npos; size_t need = 0;
        while (true) {
            int n = recv(s, b, sizeof(b), 0);
            if (n <= 0) return false;
            buf.append(b, n);
            if (hdrEnd == s8::npos) {
                size_t e = buf.find("\r\n");
                if (e == s8::npos) continue;
                if (buf.compare(0, 4, "XML ") != 0) return false;
                need = (size_t)atol(buf.c_str() + 4);
                hdrEnd = e + 2;
            }
            if (buf.size() - hdrEnd >= need) break;
        }
        out = buf.substr(hdrEnd, need);
        return true;
    }
    void close() {
        if (s != INVALID_SOCKET) { send(s, "QUIT\r\n", 6, 0); closesocket(s); s = INVALID_SOCKET; }
    }
};

// -------------------------------------------------- entradas del proyecto vMix
struct InputInfo { ws key, number, type, title; std::vector<ws> textos; };

static ws attr(const ws& tag, const ws& name) {
    ws k = L" " + name + L"=\"";
    size_t p = tag.find(k);
    if (p == ws::npos) return L"";
    p += k.size();
    size_t e = tag.find(L'"', p);
    return e == ws::npos ? L"" : decodeEntities(tag.substr(p, e - p));
}
// Lee del XML de vMix todas las entradas y los nombres de sus campos de texto (GT: "<text name=...>")
static std::vector<InputInfo> parsearEntradas(const s8& xml8) {
    ws x = fromUtf8(xml8);
    std::vector<InputInfo> r;
    size_t p = 0;
    while (true) {
        p = x.find(L"<input ", p);
        if (p == ws::npos) break;
        size_t gt = x.find(L'>', p);
        if (gt == ws::npos) break;
        ws tag = x.substr(p, gt - p);
        size_t end = (x[gt - 1] == L'/') ? gt : x.find(L"</input>", gt);
        if (end == ws::npos) end = x.size();
        InputInfo in;
        in.key = attr(tag, L"key"); in.number = attr(tag, L"number");
        in.type = attr(tag, L"type"); in.title = attr(tag, L"title");
        size_t q = gt;
        while (true) {
            q = x.find(L"<text ", q);
            if (q == ws::npos || q >= end) break;
            size_t tg = x.find(L'>', q);
            if (tg == ws::npos) break;
            in.textos.push_back(attr(x.substr(q, tg - q), L"name"));
            q = tg;
        }
        r.push_back(in);
        p = end;
    }
    return r;
}
static bool tieneCampo(const InputInfo& in, const std::vector<ws>& campos) {
    for (auto& t : in.textos)
        for (auto& c : campos)
            if (!c.empty() && lower(t) == lower(c + L".Text")) return true;
    return false;
}

// ----------------------------------------------------------------------- GUI
enum {
    ID_URL = 100, ID_HOST, ID_PORT, ID_INPUT, ID_FMT, ID_AUTO, ID_BTN_DETECT, ID_BTN_TEMA,
    ID_BTN_LEER, ID_BTN_ENVIAR, ID_LOG,
    ID_FLOC, ID_FVIS, ID_FNLOC, ID_FNVIS
};
static HWND hUrl, hHost, hPort, hInput, hFmt, hAuto, hLog, hPrev;
static HWND hFLoc, hFVis, hFNLoc, hFNVis;
static Partido g_partido;
static bool g_tiene = false;

static ws getText(HWND h) {
    int n = GetWindowTextLengthW(h);
    ws r(n + 1, 0);
    GetWindowTextW(h, &r[0], n + 1);
    r.resize(n);
    return trim(r);
}
static void log(const ws& m) {
    ws cur = getText(hLog);
    SYSTEMTIME t; GetLocalTime(&t);
    wchar_t ts[32]; swprintf_s(ts, L"[%02d:%02d:%02d] ", t.wHour, t.wMinute, t.wSecond);
    ws all = ws(ts) + m + L"\r\n";
    int len = GetWindowTextLengthW(hLog);
    SendMessageW(hLog, EM_SETSEL, len, len);
    SendMessageW(hLog, EM_REPLACESEL, FALSE, (LPARAM)all.c_str());
    (void)cur;
}
static ws iniPath() {
    wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH);
    ws s = p; size_t k = s.find_last_of(L'\\');
    return s.substr(0, k + 1) + L"quintetos.ini";
}
static bool g_dark = false;
static bool sistemaOscuro() {
    DWORD v = 1, sz = sizeof(v);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &sz);
    return v == 0;
}
static void cargarIni() {
    ws ini = iniPath(); wchar_t b[2048];
    GetPrivateProfileStringW(L"cfg", L"url", L"https://www.feb.es/competiciones/partido/2535806", b, 2048, ini.c_str()); SetWindowTextW(hUrl, b);
    GetPrivateProfileStringW(L"cfg", L"host", L"127.0.0.1", b, 2048, ini.c_str()); SetWindowTextW(hHost, b);
    GetPrivateProfileStringW(L"cfg", L"port", L"8099", b, 2048, ini.c_str()); SetWindowTextW(hPort, b);
    GetPrivateProfileStringW(L"cfg", L"input", L"* TODAS (entradas con el grafismo)", b, 2048, ini.c_str()); SetWindowTextW(hInput, b);
    GetPrivateProfileStringW(L"cfg", L"campo_lista_local", L"LIST JUGA LOC", b, 2048, ini.c_str()); SetWindowTextW(hFLoc, b);
    GetPrivateProfileStringW(L"cfg", L"campo_lista_visit", L"LIST JUGA VIS", b, 2048, ini.c_str()); SetWindowTextW(hFVis, b);
    GetPrivateProfileStringW(L"cfg", L"campo_equipo_local", L"NOMB EQUI LOC", b, 2048, ini.c_str()); SetWindowTextW(hFNLoc, b);
    GetPrivateProfileStringW(L"cfg", L"campo_equipo_visit", L"NOMB EQUI VIS", b, 2048, ini.c_str()); SetWindowTextW(hFNVis, b);
    SendMessageW(hFmt, CB_SETCURSEL, GetPrivateProfileIntW(L"cfg", L"formato", 1, ini.c_str()), 0);
    SendMessageW(hAuto, BM_SETCHECK, GetPrivateProfileIntW(L"cfg", L"auto", 0, ini.c_str()) ? BST_CHECKED : BST_UNCHECKED, 0);
    g_dark = GetPrivateProfileIntW(L"cfg", L"tema", sistemaOscuro() ? 1 : 0, ini.c_str()) == 1;
}
static void guardarIni() {
    ws ini = iniPath();
    WritePrivateProfileStringW(L"cfg", L"url", getText(hUrl).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"host", getText(hHost).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"port", getText(hPort).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"input", getText(hInput).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"campo_lista_local", getText(hFLoc).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"campo_lista_visit", getText(hFVis).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"campo_equipo_local", getText(hFNLoc).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"campo_equipo_visit", getText(hFNVis).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"formato", std::to_wstring((int)SendMessageW(hFmt, CB_GETCURSEL, 0, 0)).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"auto", SendMessageW(hAuto, BM_GETCHECK, 0, 0) == BST_CHECKED ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"tema", g_dark ? L"1" : L"0", ini.c_str());
}

static void actualizarPrevia() {
    if (!g_tiene) return;
    int f = (int)SendMessageW(hFmt, CB_GETCURSEL, 0, 0);
    ws t = L"LOCAL: " + g_partido.local.nombre + L"\r\n" + lineas(g_partido.local, true, f) +
           L"\r\n\r\nVISITANTE: " + g_partido.visitante.nombre + L"\r\n" + lineas(g_partido.visitante, false, f);
    SetWindowTextW(hPrev, t.c_str());
}

static bool enviarVmix() {
    if (!g_tiene) { log(L"Primero lee la web."); return false; }
    int f = (int)SendMessageW(hFmt, CB_GETCURSEL, 0, 0);
    ws host = getText(hHost), input = getText(hInput);
    int port = _wtoi(getText(hPort).c_str());
    if (input.empty()) { log(L"Indica la entrada de vMix (nombre, numero o TODAS)."); return false; }
    VmixConn v; ws err;
    if (!v.open(host, port ? port : 8099, err)) { log(err); return false; }

    struct { ws campo; ws valor; } envios[4] = {
        { getText(hFNLoc), upper(g_partido.local.nombre) },
        { getText(hFNVis), upper(g_partido.visitante.nombre) },
        { getText(hFLoc),  lineas(g_partido.local, true, f) },
        { getText(hFVis),  lineas(g_partido.visitante, false, f) },
    };

    // destinos: (valor del parametro Input, etiqueta para el registro)
    std::vector<std::pair<ws, ws>> destinos;
    if (input[0] == L'*') {
        s8 x;
        if (!v.xml(x)) { log(L"No se pudo leer el proyecto de vMix (comando XML)."); v.close(); return false; }
        std::vector<ws> campos = { envios[0].campo, envios[1].campo, envios[2].campo, envios[3].campo };
        for (auto& in : parsearEntradas(x))
            if (tieneCampo(in, campos))
                destinos.push_back({ in.key.empty() ? in.number : in.key, in.number + L" - " + in.title });
        if (destinos.empty()) { log(L"Ninguna entrada del proyecto contiene los campos del grafismo."); v.close(); return false; }
    } else {
        // "3 - TITULO" (elegido de la lista detectada) -> entrada numero 3
        size_t d = input.find(L" - ");
        ws sel = input;
        if (d != ws::npos && d > 0 && input.find_first_not_of(L"0123456789") == d) sel = input.substr(0, d);
        destinos.push_back({ sel, input });
    }

    bool ok = true;
    for (auto& dst : destinos) {
        log(L"Entrada " + dst.second);
        for (auto& e : envios) {
            if (e.campo.empty()) continue;
            s8 c = "FUNCTION SetText Input=" + urlEnc(dst.first) + "&SelectedName=" + urlEnc(e.campo + L".Text") +
                   "&Value=" + urlEnc(e.valor);
            ws r = v.cmd(c);
            bool good = r.find(L" OK") != ws::npos;
            if (!good) ok = false;
            log(L"   " + e.campo + L" -> " + (good ? L"OK" : r));
        }
    }
    v.close();
    return ok;
}

// Rellena la lista desplegable con las entradas del proyecto que contienen los campos del grafismo
static void detectarEntradas() {
    VmixConn v; ws err; s8 x;
    int port = _wtoi(getText(hPort).c_str());
    if (!v.open(getText(hHost), port ? port : 8099, err)) { log(err); return; }
    bool okx = v.xml(x);
    v.close();
    if (!okx) { log(L"No se pudo leer el proyecto de vMix (comando XML)."); return; }
    std::vector<ws> campos = { getText(hFNLoc), getText(hFNVis), getText(hFLoc), getText(hFVis) };
    ws actual = getText(hInput);
    SendMessageW(hInput, CB_RESETCONTENT, 0, 0);
    SendMessageW(hInput, CB_ADDSTRING, 0, (LPARAM)L"* TODAS (entradas con el grafismo)");
    int n = 0;
    for (auto& in : parsearEntradas(x)) {
        if (!tieneCampo(in, campos)) continue;
        ws it = in.number + L" - " + in.title;
        SendMessageW(hInput, CB_ADDSTRING, 0, (LPARAM)it.c_str());
        n++;
    }
    SetWindowTextW(hInput, actual.c_str());
    log(n ? L"Detectadas " + std::to_wstring(n) + L" entrada(s) con el grafismo."
          : L"No hay entradas con esos campos de texto en el proyecto.");
}

static void leerWeb() {
    ws url = getText(hUrl);
    if (url.empty()) { log(L"Introduce la URL del partido."); return; }
    log(L"Leyendo " + url + L" ...");
    SetCursor(LoadCursor(nullptr, IDC_WAIT));
    s8 html; ws err;
    if (!descargar(url, html, err)) { log(L"ERROR: " + err); return; }
    Partido p;
    if (!parsear(html, p, err)) { log(L"ERROR: " + err); return; }
    g_partido = p; g_tiene = true;
    actualizarPrevia();
    log(L"OK: " + p.local.nombre + L" (" + std::to_wstring(p.local.quinteto.size()) + L") vs " +
        p.visitante.nombre + L" (" + std::to_wstring(p.visitante.quinteto.size()) + L")");
    if (p.local.quinteto.size() != 5 || p.visitante.quinteto.size() != 5)
        log(L"AVISO: no hay 5 titulares en alguno de los equipos (acta incompleta o aun sin publicar).");
    guardarIni();
}

static HWND mk(const wchar_t* cls, const wchar_t* txt, DWORD st, int x, int y, int w, int h, HWND par, int id, DWORD ex = 0) {
    HWND c = CreateWindowExW(ex, cls, txt, WS_CHILD | WS_VISIBLE | st, x, y, w, h, par, (HMENU)(INT_PTR)id, nullptr, nullptr);
    SendMessageW(c, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    return c;
}

// ------------------------------------------------------------------ tema claro / oscuro
static HBRUSH g_brBg = nullptr, g_brEdit = nullptr;
static HWND hTema = nullptr;
static const COLORREF DK_BG = RGB(32, 32, 32), DK_EDIT = RGB(48, 48, 48), DK_TXT = RGB(235, 235, 235);

static BOOL CALLBACK temaHijo(HWND c, LPARAM) {
    wchar_t cls[32]; GetClassNameW(c, cls, 32);
    const wchar_t* t = nullptr;
    if (g_dark) t = (!_wcsicmp(cls, L"Button")) ? L"DarkMode_Explorer" : L"DarkMode_CFD";
    if (!_wcsicmp(cls, L"Static")) return TRUE;
    if (!_wcsicmp(cls, L"Button")) {   // botones normales: dibujados a mano en modo oscuro
        LONG_PTR st = GetWindowLongPtrW(c, GWL_STYLE);
        DWORD tipo = (DWORD)st & BS_TYPEMASK;
        if (tipo == BS_PUSHBUTTON || tipo == BS_OWNERDRAW) {
            SetWindowLongPtrW(c, GWL_STYLE, (st & ~(LONG_PTR)BS_TYPEMASK) | (g_dark ? BS_OWNERDRAW : BS_PUSHBUTTON));
            return TRUE;
        }
    }
    SetWindowTheme(c, t, nullptr);
    return TRUE;
}
static void aplicarTema(HWND w) {
    HBRUSH oldBg = g_brBg, oldEd = g_brEdit;
    g_brBg = CreateSolidBrush(g_dark ? DK_BG : GetSysColor(COLOR_BTNFACE));
    g_brEdit = CreateSolidBrush(g_dark ? DK_EDIT : RGB(255, 255, 255));
    BOOL d = g_dark;
    DwmSetWindowAttribute(w, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &d, sizeof(d));
    SetClassLongPtrW(w, GCLP_HBRBACKGROUND, (LONG_PTR)g_brBg);
    EnumChildWindows(w, temaHijo, 0);
    SetWindowTextW(hTema, g_dark ? L"Modo claro" : L"Modo oscuro");
    RedrawWindow(w, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
    if (oldBg) DeleteObject(oldBg);
    if (oldEd) DeleteObject(oldEd);
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)l;
        if (d->CtlType != ODT_BUTTON) break;
        bool down = d->itemState & ODS_SELECTED;
        HBRUSH b = CreateSolidBrush(down ? RGB(90, 90, 90) : RGB(64, 64, 64));
        FillRect(d->hDC, &d->rcItem, b); DeleteObject(b);
        HBRUSH fr = CreateSolidBrush(RGB(110, 110, 110));
        FrameRect(d->hDC, &d->rcItem, fr); DeleteObject(fr);
        wchar_t t[64]; GetWindowTextW(d->hwndItem, t, 64);
        SetBkMode(d->hDC, TRANSPARENT); SetTextColor(d->hDC, DK_TXT);
        SelectObject(d->hDC, GetStockObject(DEFAULT_GUI_FONT));
        DrawTextW(d->hDC, t, -1, &d->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (d->itemState & ODS_FOCUS) { RECT f = d->rcItem; InflateRect(&f, -3, -3); DrawFocusRect(d->hDC, &f); }
        return TRUE;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN:
        if (g_dark && g_brBg) {
            HDC dc = (HDC)w;
            bool edit = (m != WM_CTLCOLORSTATIC && m != WM_CTLCOLORBTN) || (HWND)l == hPrev || (HWND)l == hLog;
            SetTextColor(dc, DK_TXT);
            SetBkColor(dc, edit ? DK_EDIT : DK_BG);
            return (LRESULT)(edit ? g_brEdit : g_brBg);
        }
        break;
    case WM_CREATE: {
        int y = 10;
        mk(L"STATIC", L"URL del partido FEB:", 0, 10, y, 200, 18, h, 0);
        hUrl = mk(L"EDIT", L"", ES_AUTOHSCROLL, 10, y + 18, 560, 24, h, ID_URL, WS_EX_CLIENTEDGE);
        y += 52;
        mk(L"STATIC", L"IP vMix:", 0, 10, y + 3, 50, 18, h, 0);
        hHost = mk(L"EDIT", L"", ES_AUTOHSCROLL, 62, y, 110, 24, h, ID_HOST, WS_EX_CLIENTEDGE);
        mk(L"STATIC", L"Puerto:", 0, 182, y + 3, 45, 18, h, 0);
        hPort = mk(L"EDIT", L"", ES_NUMBER, 230, y, 55, 24, h, ID_PORT, WS_EX_CLIENTEDGE);
        mk(L"STATIC", L"Entrada:", 0, 296, y + 3, 48, 18, h, 0);
        hInput = mk(L"COMBOBOX", L"", CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL, 346, y, 157, 200, h, ID_INPUT);
        SendMessageW(hInput, CB_ADDSTRING, 0, (LPARAM)L"* TODAS (entradas con el grafismo)");
        mk(L"BUTTON", L"Detectar", BS_PUSHBUTTON, 508, y - 1, 62, 26, h, ID_BTN_DETECT);
        y += 34;
        mk(L"STATIC", L"Lista local:", 0, 10, y + 3, 70, 18, h, 0);
        hFLoc = mk(L"EDIT", L"", ES_AUTOHSCROLL, 82, y, 190, 24, h, ID_FLOC, WS_EX_CLIENTEDGE);
        mk(L"STATIC", L"Lista visit.:", 0, 290, y + 3, 70, 18, h, 0);
        hFVis = mk(L"EDIT", L"", ES_AUTOHSCROLL, 362, y, 208, 24, h, ID_FVIS, WS_EX_CLIENTEDGE);
        y += 30;
        mk(L"STATIC", L"Equipo local:", 0, 10, y + 3, 70, 18, h, 0);
        hFNLoc = mk(L"EDIT", L"", ES_AUTOHSCROLL, 82, y, 190, 24, h, ID_FNLOC, WS_EX_CLIENTEDGE);
        mk(L"STATIC", L"Equipo visit.:", 0, 290, y + 3, 70, 18, h, 0);
        hFNVis = mk(L"EDIT", L"", ES_AUTOHSCROLL, 362, y, 208, 24, h, ID_FNVIS, WS_EX_CLIENTEDGE);
        y += 34;
        mk(L"STATIC", L"Nombre:", 0, 10, y + 4, 50, 18, h, 0);
        hFmt = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 62, y, 170, 120, h, ID_FMT);
        SendMessageW(hFmt, CB_ADDSTRING, 0, (LPARAM)L"Solo apellido");
        SendMessageW(hFmt, CB_ADDSTRING, 0, (LPARAM)L"Nombre Apellido");
        SendMessageW(hFmt, CB_ADDSTRING, 0, (LPARAM)L"Apellido, Nombre (web)");
        hAuto = mk(L"BUTTON", L"Enviar a vMix al leer", BS_AUTOCHECKBOX, 245, y + 2, 170, 22, h, ID_AUTO);
        y += 34;
        mk(L"BUTTON", L"1. Leer web", BS_PUSHBUTTON, 10, y, 150, 32, h, ID_BTN_LEER);
        mk(L"BUTTON", L"2. Enviar a vMix", BS_PUSHBUTTON, 170, y, 150, 32, h, ID_BTN_ENVIAR);
        hTema = mk(L"BUTTON", L"Modo oscuro", BS_PUSHBUTTON, 450, y, 120, 32, h, ID_BTN_TEMA);
        y += 42;
        mk(L"STATIC", L"Vista previa del quinteto:", 0, 10, y, 200, 18, h, 0);
        hPrev = mk(L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_VSCROLL, 10, y + 18, 560, 160, h, 0, WS_EX_CLIENTEDGE);
        y += 186;
        mk(L"STATIC", L"Registro:", 0, 10, y, 200, 18, h, 0);
        hLog = mk(L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_VSCROLL, 10, y + 18, 560, 110, h, ID_LOG, WS_EX_CLIENTEDGE);
        cargarIni();
        aplicarTema(h);
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case ID_BTN_LEER:
            leerWeb();
            if (g_tiene && SendMessageW(hAuto, BM_GETCHECK, 0, 0) == BST_CHECKED) { enviarVmix(); }
            return 0;
        case ID_BTN_TEMA:
            g_dark = !g_dark;
            aplicarTema(h);
            guardarIni();
            return 0;
        case ID_BTN_DETECT:
            detectarEntradas();
            return 0;
        case ID_BTN_ENVIAR:
            guardarIni();
            enviarVmix();
            return 0;
        case ID_FMT:
            if (HIWORD(w) == CBN_SELCHANGE) actualizarPrevia();
            return 0;
        }
        break;
    case WM_DESTROY:
        guardarIni();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// --------------------------------------------------------------------- splash
struct Splash { HWND wnd, bar, status; HBRUSH bg; HFONT fTitulo, fPeq; };

static LRESULT CALLBACK SplashProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_CTLCOLORSTATIC) {
        HDC dc = (HDC)w;
        SetTextColor(dc, RGB(255, 255, 255));
        SetBkMode(dc, TRANSPARENT);
        return (LRESULT)GetWindowLongPtrW(h, GWLP_USERDATA);
    }
    return DefWindowProcW(h, m, w, l);
}
static Splash splashCrear(HINSTANCE hi) {
    Splash s = {};
    s.bg = CreateSolidBrush(RGB(18, 32, 58));
    s.fTitulo = CreateFontW(-30, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    s.fPeq = CreateFontW(-15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    WNDCLASSW wc = {};
    wc.lpfnWndProc = SplashProc; wc.hInstance = hi; wc.hbrBackground = s.bg;
    wc.hCursor = LoadCursor(nullptr, IDC_WAIT);
    wc.lpszClassName = L"QuintetosSplash";
    RegisterClassW(&wc);
    const int W = 460, H = 340;
    int x = (GetSystemMetrics(SM_CXSCREEN) - W) / 2, y = (GetSystemMetrics(SM_CYSCREEN) - H) / 2;
    s.wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"QuintetosSplash", L"", WS_POPUP | WS_BORDER | WS_VISIBLE,
                            x, y, W, H, nullptr, nullptr, hi, nullptr);
    SetWindowLongPtrW(s.wnd, GWLP_USERDATA, (LONG_PTR)s.bg);
    auto lbl = [&](const wchar_t* t, int yy, int hh, HFONT f, DWORD st) {
        HWND c = CreateWindowW(L"STATIC", t, WS_CHILD | WS_VISIBLE | st, 20, yy, W - 42, hh, s.wnd, nullptr, hi, nullptr);
        SendMessageW(c, WM_SETFONT, (WPARAM)f, TRUE);
        return c;
    };
    HWND logo = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_BITMAP, (W - 128) / 2 - 1, 22, 128, 128, s.wnd, nullptr, hi, nullptr);
    HANDLE bmp = LoadImageW(hi, MAKEINTRESOURCEW(101), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
    if (bmp) SendMessageW(logo, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)bmp);
    lbl(L"QUINTETOS FEB", 162, 40, s.fTitulo, SS_CENTER);
    lbl(L"enviar a vMix (GT Title por TCP)", 208, 22, s.fPeq, SS_CENTER);
    lbl(L"Versión " APP_VER_WSTR, 232, 22, s.fPeq, SS_CENTER);
    s.status = lbl(L"", 272, 22, s.fPeq, SS_LEFT);
    s.bar = CreateWindowW(PROGRESS_CLASSW, L"", WS_CHILD | WS_VISIBLE | PBS_SMOOTH, 20, 300, W - 42, 18, s.wnd, nullptr, hi, nullptr);
    SendMessageW(s.bar, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
    SendMessageW(s.bar, PBM_SETBARCOLOR, 0, RGB(255, 140, 0));
    SendMessageW(s.bar, PBM_SETBKCOLOR, 0, RGB(40, 60, 95));
    UpdateWindow(s.wnd);
    return s;
}
static void splashPaso(Splash& s, int pct, const wchar_t* txt) {
    SetWindowTextW(s.status, txt);
    SendMessageW(s.bar, PBM_SETPOS, pct, 0);
    UpdateWindow(s.wnd);
    MSG m;
    while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
}
static void splashCerrar(Splash& s) {
    DestroyWindow(s.wnd);
    DeleteObject(s.bg); DeleteObject(s.fTitulo); DeleteObject(s.fPeq);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int show) {
    INITCOMMONCONTROLSEX ic = { sizeof(ic), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&ic);
    {   // modo prueba sin ventana: quintetos.exe --cli <url> <host> <puerto> <input>  -> salida en quintetos_cli.txt
        int argc = 0; LPWSTR* av = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (argc >= 6 && ws(av[1]) == L"--cli") {
            FILE* f = nullptr; _wfopen_s(&f, L"quintetos_cli.txt", L"wb");
            auto out = [&](const ws& s) { s8 u = toUtf8(s + L"\r\n"); fwrite(u.data(), 1, u.size(), f); };
            s8 html; ws err; Partido p;
            if (!descargar(av[2], html, err) || !parsear(html, p, err)) { out(L"ERROR " + err); fclose(f); return 1; }
            out(L"LOCAL " + p.local.nombre + L"\r\n" + lineas(p.local, true, F_NOMBRE_APELLIDO));
            out(L"VISIT " + p.visitante.nombre + L"\r\n" + lineas(p.visitante, false, F_NOMBRE_APELLIDO));
            VmixConn v;
            if (v.open(av[3], _wtoi(av[4]), err)) {
                ws campos[4] = { L"NOMB EQUI LOC", L"NOMB EQUI VIS", L"LIST JUGA LOC", L"LIST JUGA VIS" };
                ws vals[4] = { p.local.nombre, p.visitante.nombre, lineas(p.local, true, F_NOMBRE_APELLIDO), lineas(p.visitante, false, F_NOMBRE_APELLIDO) };
                std::vector<ws> dest;
                if (av[5][0] == L'*') {
                    s8 x; std::vector<ws> cs(campos, campos + 4);
                    if (v.xml(x)) for (auto& in : parsearEntradas(x)) if (tieneCampo(in, cs)) dest.push_back(in.key.empty() ? in.number : in.key);
                    out(L"entradas detectadas: " + std::to_wstring(dest.size()));
                } else dest.push_back(av[5]);
                for (auto& d : dest)
                for (int i = 0; i < 4; i++)
                    out(v.cmd("FUNCTION SetText Input=" + urlEnc(d) + "&SelectedName=" + urlEnc(campos[i] + L".Text") + "&Value=" + urlEnc(vals[i])));
                v.close();
            } else out(err);
            fclose(f); return 0;
        }
    }
    INITCOMMONCONTROLSEX ic2 = { sizeof(ic2), ICC_PROGRESS_CLASS };
    InitCommonControlsEx(&ic2);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc; wc.hInstance = hi;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"QuintetosVmix";
    RegisterClassW(&wc);

    // ---- splash con barra de carga; cada paso hace una inicializacion real
    Splash sp = splashCrear(hi);
    HWND w = nullptr;
    auto paso = [&](int pct, const wchar_t* txt) { splashPaso(sp, pct, txt); Sleep(260); };
    paso(5,  L"Iniciando componentes...");
    paso(25, L"Cargando configuración...");
    GetPrivateProfileIntW(L"cfg", L"auto", 0, iniPath().c_str());
    paso(45, L"Inicializando red (Winsock)...");
    { WSADATA wd; WSAStartup(MAKEWORD(2, 2), &wd); }
    paso(65, L"Preparando lector web (WinHTTP)...");
    { HINTERNET s0 = WinHttpOpen(L"Quintetos", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0); if (s0) WinHttpCloseHandle(s0); }
    paso(85, L"Creando interfaz...");
    RECT r = { 0, 0, 585, 560 };
    AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    ws titulo = ws(APP_NAME_WSTR) + L"  v" + APP_VER_WSTR;
    w = CreateWindowW(L"QuintetosVmix", titulo.c_str(),
                      WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                      CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                      nullptr, nullptr, hi, nullptr);
    paso(100, L"Listo");
    splashCerrar(sp);
    ShowWindow(w, show);
    SetForegroundWindow(w);
    // icono de la barra de titulo / barra de tareas (grande y pequeno)
    SendMessageW(w, WM_SETICON, ICON_BIG, (LPARAM)LoadImageW(hi, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0));
    SendMessageW(w, WM_SETICON, ICON_SMALL, (LPARAM)LoadImageW(hi, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    return 0;
}
