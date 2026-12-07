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
#include <objidl.h>
#include <gdiplus.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <softpub.h>
#include <algorithm>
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
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "version.lib")
#pragma comment(lib, "wintrust.lib")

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
// Totales de equipo (fila "row-total" de la tabla de jugadores). Tiros: "mm/aa (pp%)"
struct Stats { bool ok = false; ws pts, tc, t2, t3, tl, reb, ast, rob, per, tap, fal, val; };
// Todos los jugadores de la ficha (para los rankings); id = identificador de la foto (foto.aspx?c=id)
struct Ficha { ws dorsal, nombre, id; int pts = 0, reb = 0, ast = 0, fal = 0; };
struct Equipo  { ws nombre, logoId; std::vector<Jugador> quinteto; std::vector<Ficha> jugadores; Stats est; ws marcador; std::vector<ws> parciales; };
struct Partido { Equipo local, visitante; bool enVivo = false; int cuarto = 99; ws reloj; ws pabellon, ciudad, liga, temporada, fecha, hora, jornada; };

// -------------------------------------------------------------- descarga web
static bool descargar(const ws& url, s8& out, ws& err, const ws& auth = L"") {
    URL_COMPONENTSW uc = {};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {}, path[2048] = {};
    uc.lpszHostName = host; uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path;  uc.dwUrlPathLength = 2047;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) { err = L"URL no valida"; return false; }

    HINTERNET s = WinHttpOpen(L"Mozilla/5.0 DatosFEB/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!s) { err = L"WinHttpOpen fallo"; return false; }
    WinHttpSetTimeouts(s, 8000, 8000, 10000, 15000);
    HINTERNET c = WinHttpConnect(s, host, uc.nPort, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", path, nullptr, WINHTTP_NO_REFERER,
                         WINHTTP_DEFAULT_ACCEPT_TYPES,
                         uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    bool ok = false;
    ws cab = auth.empty() ? ws() : L"Authorization: Bearer " + auth;
    if (r && WinHttpSendRequest(r, auth.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : cab.c_str(), auth.empty() ? 0 : (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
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

// "17/31 54,8%" -> "17/31 (54,8%)". El porcentaje se toma tal cual lo publica la ficha (coma y decimales);
// si faltara, se calcula con un decimal y coma.
static ws tiro(const ws& s) {
    size_t sp = s.find(L' ');
    ws mt = s.substr(0, sp);
    if (sp != ws::npos) {
        ws pc = trim(s.substr(sp + 1));
        if (!pc.empty()) return mt + L" (" + pc + L")";
    }
    int mm = 0, aa = 0;
    if (swscanf_s(mt.c_str(), L"%d/%d", &mm, &aa) != 2) return s;
    wchar_t b[32]; swprintf_s(b, L"%.1f", aa ? 100.0 * mm / aa : 0.0);
    ws pc = b; size_t d = pc.find(L'.'); if (d != ws::npos) pc[d] = L',';
    if (pc.size() > 2 && pc.substr(pc.size() - 2) == L",0") pc.resize(pc.size() - 2);
    return mt + L" (" + pc + L"%)";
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
        eq.quinteto.clear(); eq.jugadores.clear();

        size_t p = t0;
        while (true) {
            size_t tr = lo.find(L"<tr", p);
            if (tr == ws::npos || tr >= t1) break;
            size_t tre = lo.find(L"</tr>", tr);
            if (tre == ws::npos || tre > t1) tre = t1;
            ws ini, dor, nom;
            if (lo.substr(tr, lo.find(L'>', tr) - tr).find(L"row-total") != ws::npos) {
                Stats& s = eq.est; ws c;
                auto val = [&](const wchar_t* cls) { return celda(lo, html, tr, tre, cls, c) ? c : ws(L"0"); };
                s.pts = val(L"puntos"); s.tc = tiro(val(L"tiros campo")); s.t2 = tiro(val(L"tiros dos"));
                s.t3 = tiro(val(L"tiros tres")); s.tl = tiro(val(L"tiros libres")); s.reb = val(L"rebotes total");
                s.ast = val(L"asistencias"); s.rob = val(L"recuperaciones"); s.per = val(L"perdidas");
                s.tap = val(L"tapones favor"); s.fal = val(L"faltas cometidas"); s.val = val(L"valoracion");
                s.ok = true;
            } else
            if (celda(lo, html, tr, tre, L"dorsal", dor) && celda(lo, html, tr, tre, L"nombre", nom) && !nom.empty()) {
                Ficha f; f.dorsal = dor; f.nombre = nom;
                size_t a = lo.find(L"jugador.aspx", tr);
                if (a != ws::npos && a < tre) {
                    size_t c = lo.find(L"c=", a);
                    while (c != ws::npos && c < tre && c + 2 < lo.size() && !iswdigit(lo[c + 2])) c = lo.find(L"c=", c + 2);
                    if (c != ws::npos && c < tre) { size_t e = c + 2; while (e < lo.size() && iswdigit(lo[e])) e++; f.id = lo.substr(c + 2, e - c - 2); }
                }
                ws c2;
                auto num = [&](const wchar_t* cls) { return celda(lo, html, tr, tre, cls, c2) ? _wtoi(c2.c_str()) : 0; };
                f.pts = num(L"puntos"); f.reb = num(L"rebotes total"); f.ast = num(L"asistencias"); f.fal = num(L"faltas cometidas");
                eq.jugadores.push_back(f);
                if (celda(lo, html, tr, tre, L"inicial", ini) && ini.find(L'*') != ws::npos) eq.quinteto.push_back({ dor, nom });
            }
            p = tre;
        }
        idx++;
        pos = t1;
    }
    if (idx < 2 && (m.local.nombre.empty() || m.visitante.nombre.empty())) { err = L"No se reconoce la pagina del partido (revisa la URL: debe ser una ficha de partido de feb.es)."; return false; }

    // marcador final: <span class="resultado">82</span> (local, visitante)
    size_t rp = 0;
    for (int i = 0; i < 2; i++) {
        rp = lo.find(L"class=\"resultado\"", rp);
        if (rp == ws::npos) break;
        size_t g = lo.find(L'>', rp), e = lo.find(L"</span>", g);
        (i == 0 ? m.local : m.visitante).marcador = stripTags(html.substr(g + 1, e - g - 1));
        rp = e;
    }
    // datos del partido: pista (pabellon + direccion), liga, temporada, fecha y hora
    auto spanTras = [&](const wchar_t* marca, size_t desde = 0) -> ws {
        size_t p = lo.find(marca, desde);
        if (p == ws::npos) return L"";
        size_t g = lo.find(L'>', p), e = lo.find(L"</span>", g);
        return (g == ws::npos || e == ws::npos) ? L"" : trim(stripTags(html.substr(g + 1, e - g - 1)));
    };
    m.pabellon = spanTras(L"class=\"txt pabellon\"");
    m.ciudad = spanTras(L"class=\"txt direccion\"");
    { size_t k = m.ciudad.find(L" ("); if (k != ws::npos) m.ciudad = trim(m.ciudad.substr(0, k)); }
    m.liga = spanTras(L"<span class=\"liga\"");
    m.temporada = spanTras(L"<span class=\"temporada\"");
    { size_t f = lo.find(L"class=\"fecha\"");
      ws ft = f == ws::npos ? ws() : spanTras(L"class=\"txt\"", f);   // "06/12/2026 - 12:15"
      size_t d = ft.find(L" - ");
      m.fecha = d == ws::npos ? ft : trim(ft.substr(0, d));
      m.hora = d == ws::npos ? ws() : trim(ft.substr(d + 3)); }
    // escudos: <img id="...equipoLocalLogo" src="https://imagenes.feb.es/Imagen.aspx?i=1008687&ti=1">
    for (int i = 0; i < 2; i++) {
        size_t a = lo.find(i == 0 ? L"equipolocallogo" : L"equipovisitantelogo");
        if (a == ws::npos) continue;
        size_t gtp = lo.find(L'>', a), s = lo.find(L"imagen.aspx?i=", a);
        if (s == ws::npos || s > gtp) continue;
        s += 14; size_t e = s; while (e < lo.size() && iswdigit(lo[e])) e++;
        (i == 0 ? m.local : m.visitante).logoId = lo.substr(s, e - s);
    }
    // parciales por cuarto: bloque "fila parciales" con dos columnas de <span>
    size_t pp = lo.find(L"fila parciales");
    if (pp != ws::npos) {
        for (int i = 0; i < 2; i++) {
            size_t c0 = lo.find(L"columna equipo", pp);
            if (c0 == ws::npos) break;
            size_t c1 = lo.find(L"</div>", c0);
            Equipo& eq = (i == 0) ? m.local : m.visitante;
            eq.parciales.clear();
            for (size_t s = lo.find(L"<span>", c0); s != ws::npos && s < c1; s = lo.find(L"<span>", s + 1)) {
                size_t e = lo.find(L"</span>", s);
                eq.parciales.push_back(stripTags(html.substr(s + 6, e - s - 6)));
            }
            pp = c1;
        }
    }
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
struct InputInfo { ws key, number, type, title; std::vector<ws> textos; std::vector<std::pair<ws, ws>> textosVal; std::vector<ws> imagenes; };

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
            ws nm = attr(x.substr(q, tg - q), L"name");
            in.textos.push_back(nm);
            size_t ce = x.find(L"</text>", tg);
            in.textosVal.push_back({ nm, (ce != ws::npos && ce < end && x[tg - 1] != L'/') ? decodeEntities(x.substr(tg + 1, ce - tg - 1)) : ws() });
            q = tg;
        }
        q = gt;
        while (true) {
            q = x.find(L"<image ", q);
            if (q == ws::npos || q >= end) break;
            size_t tg = x.find(L'>', q);
            if (tg == ws::npos) break;
            in.imagenes.push_back(attr(x.substr(q, tg - q), L"name"));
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
    ID_URL = 100, ID_HOST, ID_PORT, ID_AUTO, ID_BTN_DETECT, ID_BTN_TEMA, ID_BTN_LEER, ID_LOG,
    ID_TAB0, ID_TAB1, ID_TAB2, ID_TAB3, ID_TAB4,
    ID_INPUT, ID_FMT, ID_FLOC, ID_FVIS, ID_FNLOC, ID_FNVIS, ID_BTN_ENVIAR,
    ID_INPUTRK, ID_FOTOS, ID_BTN_RANK,
    ID_INPUTEST, ID_BTN_ESTAD,
    ID_INPUTPC, ID_CUARTO, ID_BTN_CUARTO, ID_BTN_REINI, ID_BTN_INIT, ID_LIVE,
    ID_BTN_NUEVA, ID_ACERCA, ID_LINKFEB, ID_ANYO, ID_BTN_IRWEB
};
static HWND hUrl, hHost, hPort, hAuto, hLive, hLog, hTema, hNueva, hLinkFeb, hAnyo;
static HWND hInput, hFmt, hFLoc, hFVis, hFNLoc, hFNVis, hPrevQ;         // pestana QUINTETOS
static HWND hInputRk, hFotos, hPrevR;                                   // pestana RANKINGS
static HWND hInputEst, hPrevE;                                          // pestana ESTADISTICAS
static HWND hInputPc, hCuarto, hPrevP;                                  // pestana PARCIALES
static HWND hPrevI;                                                     // pestana INICIALIZAR DATOS
static ws g_qPartido;   // numero de partido al que pertenecen los parciales guardados
static ws g_qL[4], g_qV[4];                                             // puntos de cada cuarto guardados (vacio = sin guardar)
static const int PAGINA[5] = { 4, 0, 3, 1, 2 };                            // pagina que abre cada boton de pestana (orden visual)
static std::vector<HWND> g_pag[5];
static int g_tab = 0;
static Partido g_partido;
static bool g_tiene = false;
static bool g_silenciar = false;   // actualizacion automatica: sin llenar el registro
static s8 g_html8; static ws g_url;   // ultima pagina leida (para buscar la jornada)
static const wchar_t* TODAS = L"* TODAS (entradas con el grafismo)";

static ws getText(HWND h) {
    int n = GetWindowTextLengthW(h);
    ws r(n + 1, 0);
    GetWindowTextW(h, &r[0], n + 1);
    r.resize(n);
    return trim(r);
}
static void log(const ws& m) {
    SYSTEMTIME t; GetLocalTime(&t);
    wchar_t ts[32]; swprintf_s(ts, L"[%02d:%02d:%02d] ", t.wHour, t.wMinute, t.wSecond);
    ws all = ws(ts) + m + L"\r\n";
    int len = GetWindowTextLengthW(hLog);
    SendMessageW(hLog, EM_SETSEL, len, len);
    SendMessageW(hLog, EM_REPLACESEL, FALSE, (LPARAM)all.c_str());
}
static ws exeDir() {
    wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH);
    ws s = p; size_t k = s.find_last_of(L'\\');
    return s.substr(0, k + 1);
}
static ws iniPath() {
    ws nuevo = exeDir() + L"datosfeb.ini", viejo = exeDir() + L"quintetos.ini";
    if (GetFileAttributesW(nuevo.c_str()) == INVALID_FILE_ATTRIBUTES && GetFileAttributesW(viejo.c_str()) != INVALID_FILE_ATTRIBUTES)
        CopyFileW(viejo.c_str(), nuevo.c_str(), TRUE);   // migra la configuracion de versiones anteriores
    return nuevo;
}
static bool g_dark = false;
static bool sistemaOscuro() {
    DWORD v = 1, sz = sizeof(v);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &sz);
    return v == 0;
}

struct CampoIni { const wchar_t* clave; HWND* h; const wchar_t* def; };
static CampoIni* camposIni() {
    static CampoIni c[] = {
        { L"url", &hUrl, L"" },   // sin URL por defecto: se escribe en cada partido
        { L"host", &hHost, L"127.0.0.1" }, { L"port", &hPort, L"8099" },
        { L"input", &hInput, nullptr }, { L"input_rk", &hInputRk, nullptr }, { L"input_est", &hInputEst, nullptr }, { L"input_pc", &hInputPc, nullptr },
        { L"campo_lista_local", &hFLoc, L"LIST JUGA LOC" }, { L"campo_lista_visit", &hFVis, L"LIST JUGA VIS" },
        { L"campo_equipo_local", &hFNLoc, L"NOMB EQUI LOC" }, { L"campo_equipo_visit", &hFNVis, L"NOMB EQUI VIS" },
        { nullptr, nullptr, nullptr } };
    return c;
}
static void selTab(int n);
static void cargarIni() {
    ws ini = iniPath(); wchar_t b[2048];
    for (CampoIni* c = camposIni(); c->clave; c++) {
        GetPrivateProfileStringW(L"cfg", c->clave, c->def ? c->def : TODAS, b, 2048, ini.c_str());
        SetWindowTextW(*c->h, b);
    }
    { wchar_t ya[8] = {}; GetPrivateProfileStringW(L"cfg", L"anyo", L"", ya, 8, ini.c_str());
      int i = *ya ? (int)SendMessageW(hAnyo, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)ya) : -1; if (i >= 0) SendMessageW(hAnyo, CB_SETCURSEL, i, 0); }
    SendMessageW(hFmt, CB_SETCURSEL, GetPrivateProfileIntW(L"cfg", L"formato", 1, ini.c_str()), 0);
    SendMessageW(hAuto, BM_SETCHECK, GetPrivateProfileIntW(L"cfg", L"auto", 0, ini.c_str()) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(hLive, BM_SETCHECK, GetPrivateProfileIntW(L"cfg", L"live", 1, ini.c_str()) ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(hFotos, BM_SETCHECK, GetPrivateProfileIntW(L"cfg", L"fotos", 1, ini.c_str()) ? BST_CHECKED : BST_UNCHECKED, 0);
    g_dark = GetPrivateProfileIntW(L"cfg", L"tema", sistemaOscuro() ? 1 : 0, ini.c_str()) == 1;
    selTab(GetPrivateProfileIntW(L"cfg", L"pestana", 4, ini.c_str()));   // por defecto INICIALIZAR DATOS (pagina 4): es lo primero que hay que hacer
}
static bool g_saliendo = false;   // cierre con limpieza: no se guarda nada mas
static void guardarIni() {
    if (g_saliendo) return;
    ws ini = iniPath();
    for (CampoIni* c = camposIni(); c->clave; c++) WritePrivateProfileStringW(L"cfg", c->clave, getText(*c->h).c_str(), ini.c_str());
    { wchar_t ya[8] = {}; GetWindowTextW(hAnyo, ya, 8); WritePrivateProfileStringW(L"cfg", L"anyo", ya, ini.c_str()); }
    WritePrivateProfileStringW(L"cfg", L"formato", std::to_wstring((int)SendMessageW(hFmt, CB_GETCURSEL, 0, 0)).c_str(), ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"auto", SendMessageW(hAuto, BM_GETCHECK, 0, 0) == BST_CHECKED ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"live", SendMessageW(hLive, BM_GETCHECK, 0, 0) == BST_CHECKED ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"fotos", SendMessageW(hFotos, BM_GETCHECK, 0, 0) == BST_CHECKED ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"tema", g_dark ? L"1" : L"0", ini.c_str());
    WritePrivateProfileStringW(L"cfg", L"pestana", std::to_wstring(g_tab).c_str(), ini.c_str());
}

// ------------------------------------------------------------------ rankings
struct RkFila { ws nombre, valor, id; };
static const wchar_t* RK_UNIDAD[4] = { L"PTS", L"REB", L"ASI", L"FP" };
static const wchar_t* RK_CAT[4] = { L"PUNTOS", L"REBOTES", L"ASISTENCIAS", L"FALTAS" };

// "31. M. TEAGUE" (formato de la web): dorsal + inicial del nombre + apellido(s)
static ws nombreRank(const Ficha& f) {
    size_t c = f.nombre.find(L',');
    ws ape = trim(c == ws::npos ? f.nombre : f.nombre.substr(0, c));
    ws nom = c == ws::npos ? L"" : trim(f.nombre.substr(c + 1));
    return f.dorsal + L". " + (nom.empty() ? L"" : ws(1, nom[0]) + L". ") + ape;
}
// 3 mejores de la categoria (0 pts, 1 reb, 2 ast, 3 faltas); empates por dorsal; se omiten los valores 0
static std::vector<RkFila> top3(const Equipo& e, int cat) {
    std::vector<Ficha> v = e.jugadores;
    auto val = [&](const Ficha& f) { return cat == 0 ? f.pts : cat == 1 ? f.reb : cat == 2 ? f.ast : f.fal; };
    std::stable_sort(v.begin(), v.end(), [&](const Ficha& a, const Ficha& b) {
        if (val(a) != val(b)) return val(a) > val(b);
        return _wtoi(a.dorsal.c_str()) < _wtoi(b.dorsal.c_str());
    });
    std::vector<RkFila> r;
    for (auto& f : v) { if (r.size() == 3 || val(f) <= 0) break; r.push_back({ nombreRank(f), std::to_wstring(val(f)) + L" " + RK_UNIDAD[cat], f.id }); }
    return r;
}

// ------------------------------------------------------------------ fotos (GDI+)
// Carpetas de imagenes. Normalmente junto al exe; si ahi no se puede escribir (carpeta protegida,
// antivirus, exe en un sitio de solo lectura) se usa C:\ProgramData\DATOS FEB, que vMix tambien puede leer.
static ws dirComun() {
    wchar_t p[MAX_PATH] = {};
    if (SHGetFolderPathW(nullptr, CSIDL_COMMON_APPDATA, nullptr, SHGFP_TYPE_CURRENT, p) != S_OK) GetTempPathW(MAX_PATH, p);
    ws d = p; if (!d.empty() && d.back() != L'\\') d += L'\\';
    return d + L"DATOS FEB\\";
}
static bool sePuedeEscribir(const ws& dir) {   // dir termina en barra
    ws f = dir + L"_prueba.tmp";
    HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0; bool ok = WriteFile(h, "x", 1, &n, nullptr) && n == 1;
    CloseHandle(h);
    return ok;
}
static ws carpetaImagenes(const wchar_t* nombre) {
    ws d = exeDir() + nombre;
    CreateDirectoryW(d.c_str(), nullptr);
    if (sePuedeEscribir(d + L"\\")) return d + L"\\";
    DWORD err = GetLastError();
    ws base = dirComun(); CreateDirectoryW(base.c_str(), nullptr);
    ws alt = base + nombre; CreateDirectoryW(alt.c_str(), nullptr);
    static std::vector<ws> avisadas;
    if (std::find(avisadas.begin(), avisadas.end(), d) == avisadas.end()) {
        avisadas.push_back(d);
        log(L"No se puede escribir en " + d + L" (error de Windows " + std::to_wstring(err) + L"). Se usa " + alt);
    }
    return alt + L"\\";
}
static int borrarContenido(const ws& dir) {   // borra los ficheros, no la carpeta
    WIN32_FIND_DATAW fd; int n = 0;
    HANDLE f = FindFirstFileW((dir + L"*").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE) return 0;
    do { if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && DeleteFileW((dir + fd.cFileName).c_str())) n++; } while (FindNextFileW(f, &fd));
    FindClose(f);
    return n;
}
static ws fotosDir() { return carpetaImagenes(L"fotos"); }
static bool clsidPng(CLSID* out) {
    UINT n = 0, sz = 0; Gdiplus::GetImageEncodersSize(&n, &sz);
    if (!sz) return false;
    std::vector<char> buf(sz); auto* enc = (Gdiplus::ImageCodecInfo*)buf.data();
    Gdiplus::GetImageEncoders(n, sz, enc);
    for (UINT i = 0; i < n; i++) if (!wcscmp(enc[i].MimeType, L"image/png")) { *out = enc[i].Clsid; return true; }
    return false;
}
// foto de cuerpo entero (250x338) -> recorte cabeza y hombros -> PNG 96x96
static bool procesarFoto(const s8& raw, const ws& salida, ws& err) {
    IStream* st = SHCreateMemStream((const BYTE*)raw.data(), (UINT)raw.size());
    if (!st) { err = L"sin memoria"; return false; }
    bool ok = false;
    err = L"la web no devolvio una imagen";
    {
        Gdiplus::Bitmap src(st);
        if (src.GetLastStatus() == Gdiplus::Ok && src.GetWidth() > 10) {
            int W = (int)src.GetWidth(), H = (int)src.GetHeight();
            int cs = (int)(W * 0.78), cx = (W - cs) / 2, cy = (int)(H * 0.025);
            if (cy + cs > H) cs = H - cy;
            Gdiplus::Bitmap dst(96, 96, PixelFormat32bppARGB);
            Gdiplus::Graphics g(&dst);
            g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            g.DrawImage(&src, Gdiplus::Rect(0, 0, 96, 96), cx, cy, cs, cs, Gdiplus::UnitPixel);
            CLSID png; ok = clsidPng(&png) && dst.Save(salida.c_str(), &png) == Gdiplus::Ok;
            if (!ok) { err = L"no se pudo guardar " + salida; DeleteFileW(salida.c_str()); }
        }
    }
    st->Release();
    return ok;
}
static ws fotoPlaceholder() {
    ws p = fotosDir() + L"_sin_foto.png";
    if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) return p;
    Gdiplus::Bitmap bmp(96, 96, PixelFormat32bppARGB);
    Gdiplus::Graphics g(&bmp);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.Clear(Gdiplus::Color(255, 222, 223, 223));
    Gdiplus::SolidBrush br(Gdiplus::Color(255, 160, 161, 164));
    g.FillEllipse(&br, 30, 14, 36, 40);
    g.FillEllipse(&br, 10, 58, 76, 70);
    CLSID png; if (clsidPng(&png) && bmp.Save(p.c_str(), &png) == Gdiplus::Ok) return p;
    DeleteFileW(p.c_str());
    return L"";   // sin fichero no se envia nada a vMix (daria "formato de imagen no valido")
}
// devuelve la ruta local del PNG de la foto del jugador (la descarga la primera vez)
static ws fotoLocal(const ws& id) {
    if (id.empty()) return fotoPlaceholder();
    ws p = fotosDir() + id + L".png";
    if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) return p;
    s8 raw; ws err;
    if (descargar(L"https://imagenes.feb.es/foto.aspx?c=" + id, raw, err) && procesarFoto(raw, p, err)) return p;
    log(L"   sin foto para el jugador " + id + L": " + err);
    return fotoPlaceholder();
}

// ------------------------------------------------------------------ vista previa
static void actualizarPrevia() {
    if (!g_tiene) return;
    int f = (int)SendMessageW(hFmt, CB_GETCURSEL, 0, 0);
    const Equipo& L = g_partido.local; const Equipo& V = g_partido.visitante;

    SetWindowTextW(hPrevQ, (L"LOCAL: " + L.nombre + L"\r\n" + lineas(L, true, f) +
                            L"\r\n\r\nVISITANTE: " + V.nombre + L"\r\n" + lineas(V, false, f)).c_str());

    ws r;
    for (int t = 0; t < 2; t++) {
        const Equipo& q = t ? V : L;
        r += (t ? L"\r\nVISITANTE: " : L"LOCAL: ") + q.nombre + L"\r\n";
        for (int c = 0; c < 4; c++) {
            r += ws(L"  ") + RK_CAT[c] + L":  ";
            auto top = top3(q, c);
            for (size_t i = 0; i < top.size(); i++) r += (i ? L"  |  " : L"") + top[i].nombre + L" (" + top[i].valor + L")";
            r += L"\r\n";
        }
    }
    SetWindowTextW(hPrevR, r.c_str());

    const Stats& a = L.est; const Stats& b = V.est;
    if (a.ok && b.ok) {
        auto fila = [](const wchar_t* n, const ws& x, const ws& y) { return ws(n) + L":   " + x + L"   |   " + y + L"\r\n"; };
        ws t = L"LOCAL: " + L.nombre + L"   |   VISITANTE: " + V.nombre + L"\r\nMarcador " + L.marcador + L" - " + V.marcador + L"\r\n\r\n" +
               fila(L"Puntos", a.pts, b.pts) + fila(L"Tiros de campo", a.tc, b.tc) + fila(L"Tiros de 2", a.t2, b.t2) +
               fila(L"Tiros de 3", a.t3, b.t3) + fila(L"Tiros libres", a.tl, b.tl) + fila(L"Rebotes", a.reb, b.reb) +
               fila(L"Asistencias", a.ast, b.ast) + fila(L"Robos", a.rob, b.rob) + fila(L"Perdidas", a.per, b.per) +
               fila(L"Tapones", a.tap, b.tap) + fila(L"Faltas", a.fal, b.fal) + fila(L"Valoracion", a.val, b.val);
        SetWindowTextW(hPrevE, t.c_str());
    }
}

// ------------------------------------------------------------------ envio a vMix
typedef std::vector<std::pair<ws, ws>> Envios;   // (campo, valor); un campo que empieza por '@' es una imagen (SetImage)

// true si la IP/nombre de vMix es este mismo ordenador (las imagenes se envian como rutas de este disco)
static bool esEsteEquipo(const ws& host) {
    auto direcciones = [](const char* h) {
        std::vector<unsigned long> v; addrinfo pista = {}, *r = nullptr; pista.ai_family = AF_INET;
        if (getaddrinfo(h, nullptr, &pista, &r) == 0) {
            for (addrinfo* a = r; a; a = a->ai_next) v.push_back(((sockaddr_in*)a->ai_addr)->sin_addr.s_addr);
            freeaddrinfo(r);
        }
        return v;
    };
    char yo[256] = {}; gethostname(yo, 255);
    std::vector<unsigned long> mias = direcciones(yo);
    for (unsigned long ip : direcciones(toUtf8(host).c_str()))
        if ((ntohl(ip) >> 24) == 127 || std::find(mias.begin(), mias.end(), ip) != mias.end()) return true;
    return false;
}

// Envia una lista de textos/imagenes a la entrada elegida ("* TODAS" = todas las que contengan los campos clave)
static bool enviarA(const ws& input, const Envios& envios, const std::vector<ws>& claves) {
    ws host = getText(hHost);
    int port = _wtoi(getText(hPort).c_str());
    if (input.empty()) { log(L"Indica la entrada de vMix (nombre, numero o TODAS)."); return false; }
    VmixConn v; ws err;
    if (!v.open(host, port ? port : 8099, err)) { log(err); return false; }
    if (!g_silenciar && std::any_of(envios.begin(), envios.end(), [](const std::pair<ws, ws>& e) { return !e.first.empty() && e.first[0] == L'@'; }) && !esEsteEquipo(host))
        log(L"AVISO: vMix esta en otro ordenador (" + host + L"). Las fotos y escudos se guardan en este y vMix no podra abrirlos: ejecuta DATOS FEB en el ordenador de vMix.");

    std::vector<std::pair<ws, ws>> destinos;   // (valor del parametro Input, etiqueta)
    if (input[0] == L'*') {
        s8 x;
        if (!v.xml(x)) { log(L"No se pudo leer el proyecto de vMix (comando XML)."); v.close(); return false; }
        for (auto& in : parsearEntradas(x))
            if (tieneCampo(in, claves))
                destinos.push_back({ in.key.empty() ? in.number : in.key, in.number + L" - " + in.title });
        if (destinos.empty()) { log(L"Ninguna entrada del proyecto contiene los campos del grafismo."); v.close(); return false; }
    } else {
        size_t d = input.find(L" - ");   // "3 - TITULO" (elegido de la lista detectada) -> entrada 3
        ws sel = input;
        if (d != ws::npos && d > 0 && input.find_first_not_of(L"0123456789") == d) sel = input.substr(0, d);
        destinos.push_back({ sel, input });
    }

    bool ok = true;
    for (auto& dst : destinos) {
        if (!g_silenciar) log(L"Entrada " + dst.second);
        int n = 0;
        for (auto& e : envios) {
            if (e.first.empty()) continue;
            bool img = e.first[0] == L'@';
            if (img && e.second.empty()) continue;   // no hay fichero de imagen que mandar
            ws campo = img ? e.first.substr(1) : e.first;
            s8 c = (img ? "FUNCTION SetImage Input=" : "FUNCTION SetText Input=") + urlEnc(dst.first) +
                   "&SelectedName=" + urlEnc(campo + (img ? L".Source" : L".Text")) + "&Value=" + urlEnc(e.second);
            ws r = v.cmd(c);
            if (r.find(L" OK") != ws::npos) n++;
            else { ok = false; log(L"   " + campo + L" -> " + r); }
        }
        if (!g_silenciar) log(L"   " + std::to_wstring(n) + L"/" + std::to_wstring(envios.size()) + L" campos enviados");
    }
    v.close();
    return ok;
}

static bool enviarQuintetos() {
    if (!g_tiene) { log(L"Primero lee la web."); return false; }
    if (g_partido.local.jugadores.empty() || g_partido.visitante.jugadores.empty()) { log(L"La web aun no trae los jugadores (acta sin abrir)."); return false; }
    int f = (int)SendMessageW(hFmt, CB_GETCURSEL, 0, 0);
    Envios e = {
        { getText(hFNLoc), upper(g_partido.local.nombre) },
        { getText(hFNVis), upper(g_partido.visitante.nombre) },
        { getText(hFLoc),  lineas(g_partido.local, true, f) },
        { getText(hFVis),  lineas(g_partido.visitante, false, f) },
    };
    return enviarA(getText(hInput), e, { e[0].first, e[1].first, e[2].first, e[3].first });
}

// Grafismo 10_ESTADISTICAS: campos R01..R12 LOC/VIS, EQUIPO LOC/VIS, MARCADOR y PIE
static bool enviarEstadisticas() {
    if (!g_tiene) { log(L"Primero lee la web."); return false; }
    const Equipo& L = g_partido.local; const Equipo& V = g_partido.visitante;
    if (!L.est.ok || !V.est.ok) { log(L"La web no trae totales de equipo (acta sin publicar?)."); return false; }
    auto col = [](const Stats& s) { return std::vector<ws>{ s.pts, s.tc, s.t2, s.t3, s.tl, s.reb, s.ast, s.rob, s.per, s.tap, s.fal, s.val }; };
    auto cl = col(L.est), cv = col(V.est);
    Envios e;
    for (int i = 0; i < 12; i++) {
        wchar_t n[8]; swprintf_s(n, L"R%02d", i + 1);
        e.push_back({ ws(n) + L" LOC", cl[i] });
        e.push_back({ ws(n) + L" VIS", cv[i] });
    }
    e.push_back({ L"EQUIPO LOC", upper(L.nombre) });
    e.push_back({ L"EQUIPO VIS", upper(V.nombre) });
    e.push_back({ L"MARCADOR", L.marcador + L" - " + V.marcador });
    ws pie = L"PARCIALES  ";
    for (size_t i = 0; i < L.parciales.size() && i < V.parciales.size(); i++)
        pie += (i ? L"  /  " : L"") + L.parciales[i] + L"-" + V.parciales[i];
    e.push_back({ L"PIE", pie });
    return enviarA(getText(hInputEst), e, { L"R01 LOC", L"R12 VIS" });
}

// Grafismo 11_RANKINGS: L01..L12 / V01..V12 (NOM, VAL, FOTO), EQUIPO LOC/VIS. Cuatro bloques de 3 por equipo.
static bool enviarRankings() {
    if (!g_tiene) { log(L"Primero lee la web."); return false; }
    const Equipo& L = g_partido.local; const Equipo& V = g_partido.visitante;
    if (L.jugadores.empty() || V.jugadores.empty()) { log(L"La web no trae jugadores (acta sin publicar?)."); return false; }
    bool fotos = SendMessageW(hFotos, BM_GETCHECK, 0, 0) == BST_CHECKED;
    if (fotos && !g_silenciar) log(L"Preparando fotos (la primera vez se descargan)...");
    Envios e;
    for (int t = 0; t < 2; t++) {
        const Equipo& q = t ? V : L;
        for (int c = 0; c < 4; c++) {
            auto top = top3(q, c);
            for (int r = 0; r < 3; r++) {
                wchar_t n[8]; swprintf_s(n, L"%c%02d", t ? L'V' : L'L', c * 3 + r + 1);
                bool hay = r < (int)top.size();
                e.push_back({ ws(n) + L" NOM", hay ? top[r].nombre : L"" });
                e.push_back({ ws(n) + L" VAL", hay ? top[r].valor : L"" });
                if (fotos) e.push_back({ L"@" + ws(n) + L" FOTO", hay ? fotoLocal(top[r].id) : fotoPlaceholder() });
            }
        }
    }
    e.push_back({ L"EQUIPO LOC", upper(L.nombre) });
    e.push_back({ L"EQUIPO VIS", upper(V.nombre) });
    return enviarA(getText(hInputRk), e, { L"L01 NOM", L"V12 VAL" });
}


// ------------------------------------------------------------------ parciales por cuarto (grafismo 09_PUNTOS_CUARTOS)
static ws sumaCuartos(const ws* q) {
    int s = 0; bool alguno = false;
    for (int i = 0; i < 4; i++) if (!q[i].empty()) { s += _wtoi(q[i].c_str()); alguno = true; }
    return alguno ? std::to_wstring(s) : ws();
}
static void guardarCuartos() {
    ws ini = iniPath();
    for (int i = 0; i < 4; i++) {
        WritePrivateProfileStringW(L"parciales", (L"loc" + std::to_wstring(i + 1)).c_str(), g_qL[i].c_str(), ini.c_str());
        WritePrivateProfileStringW(L"parciales", (L"vis" + std::to_wstring(i + 1)).c_str(), g_qV[i].c_str(), ini.c_str());
    }
}
static void cargarCuartos() {
    ws ini = iniPath(); wchar_t b[64];
    for (int i = 0; i < 4; i++) {
        GetPrivateProfileStringW(L"parciales", (L"loc" + std::to_wstring(i + 1)).c_str(), L"", b, 64, ini.c_str()); g_qL[i] = b;
        GetPrivateProfileStringW(L"parciales", (L"vis" + std::to_wstring(i + 1)).c_str(), L"", b, 64, ini.c_str()); g_qV[i] = b;
    }
    GetPrivateProfileStringW(L"parciales", L"partido", L"", b, 64, ini.c_str()); g_qPartido = b;
}
static void actualizarPreviaP() {
    ws t = g_tiene ? (g_partido.local.nombre + L"   |   " + g_partido.visitante.nombre + L"\r\n\r\n") : ws(L"(lee la web para ver los equipos)\r\n\r\n");
    for (int i = 0; i < 4; i++)
        t += L"Cuarto " + std::to_wstring(i + 1) + L":   " + (g_qL[i].empty() ? ws(L"-") : g_qL[i]) + L"   |   " + (g_qV[i].empty() ? ws(L"-") : g_qV[i]) + L"\r\n";
    ws a = sumaCuartos(g_qL), b = sumaCuartos(g_qV);
    t += L"TOTAL:      " + (a.empty() ? ws(L"-") : a) + L"   |   " + (b.empty() ? ws(L"-") : b);
    if (g_tiene && g_partido.enVivo && !g_partido.local.parciales.empty() && !g_partido.visitante.parciales.empty())   // cuarto en juego (provisional, aun sin guardar)
        t += L"\r\n\r\nEn juego (" + g_partido.reloj + L"):  " + g_partido.local.parciales.back() + L"   |   " + g_partido.visitante.parciales.back();
    SetWindowTextW(hPrevP, t.c_str());
}
// campos del grafismo: "1 C LOC".."4 C LOC", "1 C VIS".."4 C VIS", TOTAL LOC/VIS, EQUIPO LOC/VIS
static bool enviarParciales() {
    Envios e;
    for (int i = 0; i < 4; i++) {
        e.push_back({ std::to_wstring(i + 1) + L" C LOC", g_qL[i] });
        e.push_back({ std::to_wstring(i + 1) + L" C VIS", g_qV[i] });
    }
    e.push_back({ L"TOTAL LOC", sumaCuartos(g_qL) });
    e.push_back({ L"TOTAL VIS", sumaCuartos(g_qV) });
    if (g_tiene) {
        e.push_back({ L"EQUIPO LOC", upper(g_partido.local.nombre) });
        e.push_back({ L"EQUIPO VIS", upper(g_partido.visitante.nombre) });
    }
    return enviarA(getText(hInputPc), e, { L"1 C LOC", L"TOTAL VIS" });
}
static bool leerWeb(bool silencio = false);
// Al acabar un cuarto: lee la web, guarda los tantos de ese cuarto de cada equipo y envia el grafismo con lo acumulado
static void guardarCuarto() {
    int n = (int)SendMessageW(hCuarto, CB_GETCURSEL, 0, 0) + 1;
    if (n < 1) n = 1;
    if (!leerWeb()) return;
    const auto& pl = g_partido.local.parciales; const auto& pv = g_partido.visitante.parciales;
    if ((int)pl.size() < n || (int)pv.size() < n || pl[n - 1].empty() || pv[n - 1].empty()) {
        log(L"La web aun no trae los puntos del cuarto " + std::to_wstring(n) + L".");
        return;
    }
    g_qL[n - 1] = pl[n - 1]; g_qV[n - 1] = pv[n - 1];
    guardarCuartos();
    actualizarPreviaP();
    log(L"Cuarto " + std::to_wstring(n) + L" guardado: " + g_qL[n - 1] + L" - " + g_qV[n - 1] +
        L"  (acumulado " + sumaCuartos(g_qL) + L" - " + sumaCuartos(g_qV) + L")");
    if (n < 4) SendMessageW(hCuarto, CB_SETCURSEL, n, 0);
    enviarParciales();
}

// ------------------------------------------------------------------ inicializar datos: nombres y escudos en todos los grafismos
static ws escudosDir() { return carpetaImagenes(L"escudos"); }
static ws escudoLocal(const ws& id) {   // PNG del escudo del equipo (se descarga la primera vez); vacio si no hay
    if (id.empty()) return L"";
    ws p = escudosDir() + id + L".png";
    if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) return p;
    s8 raw; ws err;
    if (!descargar(L"https://imagenes.feb.es/Imagen.aspx?i=" + id + L"&ti=1", raw, err)) { log(L"   sin escudo " + id + L": " + err); return L""; }
    IStream* st = SHCreateMemStream((const BYTE*)raw.data(), (UINT)raw.size());
    if (!st) return L"";
    bool ok = false;
    { Gdiplus::Bitmap src(st); CLSID png; ok = src.GetLastStatus() == Gdiplus::Ok && clsidPng(&png) && src.Save(p.c_str(), &png) == Gdiplus::Ok; }
    st->Release();
    if (!ok) { DeleteFileW(p.c_str()); log(L"   escudo " + id + L": no es una imagen valida o no se pudo guardar " + p); return L""; }
    return p;
}

// Numero de jornada: la ficha no lo trae. Se busca el partido en el calendario de su competicion (calendario.aspx?g=..&t=..),
// que se localiza por el nombre de la liga en el menu de la propia pagina.
static ws g_dbg;
static ws buscarJornada(const s8& html8, const ws& url, const Partido& m) {
    ws html = fromUtf8(html8), lo = lower(html);
    ws id; { size_t e = url.size(); while (e > 0 && !iswdigit(url[e - 1])) e--; size_t b = e; while (b > 0 && iswdigit(url[b - 1])) b--; id = url.substr(b, e - b); }
    if (id.empty() || m.liga.empty()) return L"";
    ws anio = m.temporada.substr(0, 4), g, t;
    for (size_t p = lo.find(L"menu-item-liga\">"); p != ws::npos && g.empty(); p = lo.find(L"menu-item-liga\">", p + 1)) {
        size_t a = p + 16, e = lo.find(L"</span>", a);
        if (e == ws::npos) break;
        if (upper(trim(stripTags(html.substr(a, e - a)))) != upper(m.liga)) continue;
        size_t c = lo.find(L"calendario.aspx?g=", e);
        if (c == ws::npos || c - e > 1500) continue;
        size_t b1 = c + 18, e1 = b1; while (e1 < lo.size() && iswdigit(lo[e1])) e1++;
        size_t tp = lo.find(L"t=", e1); if (tp == ws::npos || tp - e1 > 12) continue;
        size_t e2 = tp + 2; while (e2 < lo.size() && iswdigit(lo[e2])) e2++;
        ws gg = lo.substr(b1, e1 - b1), tt = lo.substr(tp + 2, e2 - tp - 2);
        if (anio.empty() || tt == anio) { g = gg; t = tt; }
    }
    g_dbg = L"g=" + g + L" t=" + t + L" id=" + id;
    if (g.empty()) return L"";
    s8 cal; ws err;
    if (!descargar(L"https://www.feb.es/competiciones/calendario/" + g + L"/" + t, cal, err)) { g_dbg += L" ERR " + err; return L""; }
    g_dbg += L" cal=" + std::to_wstring(cal.size());
    ws cl = lower(fromUtf8(cal));
    size_t pp = cl.find(L"partido.aspx?p=" + id);
    if (pp == ws::npos) return L"";
    size_t j = cl.rfind(L"jornada ", pp);
    if (j == ws::npos) return L"";
    size_t b = j + 8, e = b; while (e < cl.size() && iswdigit(cl[e])) e++;
    return cl.substr(b, e - b);
}

// ------------------------------------------------------------------ datos en directo (API de estadisticas de la FEB)
// La ficha estatica no trae jugadores ni parciales mientras el partido esta en juego: la propia web los carga por JavaScript
// desde LiveStats.API con el token publico que incluye en su HTML. Aqui se hace la misma peticion (solo lectura).
struct JV {
    char t = 'n';   // n nulo, s texto/numero, a lista, o objeto
    std::string s; std::vector<JV> a; std::vector<std::pair<std::string, JV>> o;
    const JV& operator[](const char* k) const { static const JV nul; for (auto& p : o) if (p.first == k) return p.second; return nul; }
    const JV& at(size_t i) const { static const JV nul; return i < a.size() ? a[i] : nul; }
    ws w() const { return fromUtf8(s); }
};
struct JsonP {
    const std::string& x; size_t p = 0;
    explicit JsonP(const std::string& s) : x(s) {}
    void ws_() { while (p < x.size() && (x[p] == ' ' || x[p] == '\n' || x[p] == '\r' || x[p] == '\t')) p++; }
    std::string str() {
        std::string r; p++;   // comilla de apertura
        while (p < x.size() && x[p] != '"') {
            if (x[p] == '\\' && p + 1 < x.size()) {
                char c = x[++p];
                if (c == 'u' && p + 4 < x.size()) {
                    unsigned cp = (unsigned)strtoul(x.substr(p + 1, 4).c_str(), nullptr, 16); p += 4;
                    if (cp < 0x80) r += (char)cp;
                    else if (cp < 0x800) { r += (char)(0xC0 | (cp >> 6)); r += (char)(0x80 | (cp & 0x3F)); }
                    else { r += (char)(0xE0 | (cp >> 12)); r += (char)(0x80 | ((cp >> 6) & 0x3F)); r += (char)(0x80 | (cp & 0x3F)); }
                } else r += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c;
            } else r += x[p];
            p++;
        }
        p++; return r;
    }
    JV val() {
        JV v; ws_();
        if (p >= x.size()) return v;
        char c = x[p];
        if (c == '{') {
            v.t = 'o'; p++; ws_();
            while (p < x.size() && x[p] != '}') {
                ws_(); std::string k = str(); ws_(); if (x[p] == ':') p++;
                v.o.push_back({ k, val() }); ws_(); if (x[p] == ',') p++; ws_();
            }
            p++;
        } else if (c == '[') {
            v.t = 'a'; p++; ws_();
            while (p < x.size() && x[p] != ']') { v.a.push_back(val()); ws_(); if (x[p] == ',') p++; ws_(); }
            p++;
        } else if (c == '"') { v.t = 's'; v.s = str(); }
        else { size_t b = p; while (p < x.size() && x[p] != ',' && x[p] != '}' && x[p] != ']') p++;
               std::string lit = x.substr(b, p - b); if (lit != "null") { v.t = 's'; v.s = lit; } }
        return v;
    }
};
static ws tiroApi(const JV& m, const JV& a, const JV& pc) {   // "17/31 (54,8%)" como lo publica la ficha (sin ",0")
    ws p = pc.w(); if (p.size() > 2 && p.substr(p.size() - 2) == L",0") p.resize(p.size() - 2);
    return m.w() + L"/" + a.w() + L" (" + p + L"%)";
}
static ws apellidoPrimero(const ws& n) {   // "O. HANZLIK" -> "HANZLIK, O." (formato de la ficha estatica)
    size_t k = n.find(L". ");
    if (k == ws::npos || k > 3) return trim(n);
    return trim(n.substr(k + 2)) + L", " + trim(n.substr(0, k + 1));
}
static bool rellenarDesdeApi(const s8& html8, const ws& url, Partido& p, ws& err) {
    size_t t0 = html8.find("_ctl0_token");
    size_t v0 = t0 == std::string::npos ? t0 : html8.find("value=\"", t0);
    if (v0 == std::string::npos) { err = L"la pagina no incluye acceso a los datos en directo"; return false; }
    v0 += 7; std::string tok = html8.substr(v0, html8.find('"', v0) - v0);
    ws id; { size_t e = url.size(); while (e > 0 && !iswdigit(url[e - 1])) e--; size_t b = e; while (b > 0 && iswdigit(url[b - 1])) b--; id = url.substr(b, e - b); }
    if (id.empty()) { err = L"no se reconoce el numero de partido en la URL"; return false; }
    s8 raw;
    if (!descargar(L"https://intrafeb.feb.es/LiveStats.API/api/v1/BoxScore/" + id, raw, err, fromUtf8(tok))) return false;
    JsonP jp(raw); JV j = jp.val();
    const JV& hd = j["HEADER"]; const JV& teams = hd["TEAM"];
    if (teams.a.size() != 2 || j["BOXSCORE"]["TEAM"].a.size() != 2) { err = L"el partido aun no tiene datos en directo"; return false; }
    p.enVivo = hd["statusText"].s == "IN_PROGRESS"; p.cuarto = p.enVivo ? atoi(hd["quarter"].s.c_str()) : 99; p.reloj = L"C" + hd["quarter"].w() + L" " + hd["time"].w();
    // quinteto inicial: sustituciones "Entra a pista" anteriores a la primera jugada del cuarto 1
    JV jk;   // jugada a jugada (solo en KeyFacts): de ahi sale el quinteto inicial
    { s8 raw2; ws e2; if (descargar(L"https://intrafeb.feb.es/LiveStats.API/api/v1/KeyFacts/" + id, raw2, e2, fromUtf8(tok))) { JsonP jp2(raw2); jk = jp2.val(); } }
    std::vector<const JV*> lines; for (auto& l : jk["PLAYBYPLAY"]["LINES"].a) lines.push_back(&l);
    std::sort(lines.begin(), lines.end(), [](const JV* a, const JV* b) { return atoi((*a)["num"].s.c_str()) < atoi((*b)["num"].s.c_str()); });
    std::vector<std::string> inicio;
    for (auto l : lines) {
        std::string ac = (*l)["action"].s;
        if (ac == "subst" && (*l)["quarter"].s == "1") { if ((*l)["text"].s.find("Entra") != std::string::npos) inicio.push_back((*l)["idPlayer"].s); }
        else if (ac != "period") break;
    }
    for (int t = 0; t < 2; t++) {
        Equipo& e = t ? p.visitante : p.local;
        const JV& tm = teams.at(t); const JV& bt = j["BOXSCORE"]["TEAM"].at(t);
        if (e.nombre.empty()) e.nombre = tm["name"].w();
        if (e.logoId.empty()) { std::string lg = tm["logo"].s; size_t k = lg.find("i="); if (k != std::string::npos) { size_t q = k + 2; while (q < lg.size() && isdigit((unsigned char)lg[q])) q++; e.logoId = fromUtf8(lg.substr(k + 2, q - k - 2)); } }
        e.marcador = tm["pts"].w();
        e.parciales.clear();
        for (auto& q : hd["QUARTERS"]["QUARTER"].a) e.parciales.push_back((t ? q["scoreB"] : q["scoreA"]).w());
        e.jugadores.clear(); e.quinteto.clear();
        for (auto& pl : bt["PLAYER"].a) {
            Ficha f; f.dorsal = pl["no"].w(); f.nombre = apellidoPrimero(pl["name"].w()); f.id = pl["id"].w();
            f.pts = atoi(pl["pts"].s.c_str()); f.reb = atoi(pl["reb"].s.c_str()); f.ast = atoi(pl["assist"].s.c_str()); f.fal = atoi(pl["pf"].s.c_str());
            e.jugadores.push_back(f);
            for (auto& i : inicio) if (i == pl["id"].s) e.quinteto.push_back({ f.dorsal, f.nombre });
        }
        std::sort(e.quinteto.begin(), e.quinteto.end(), [](const Jugador& a, const Jugador& b) { return _wtoi(a.dorsal.c_str()) < _wtoi(b.dorsal.c_str()); });
        const JV& T = bt["TOTAL"];
        if (T.t == 'o') {
            Stats& s = e.est;
            s.pts = T["pts"].w(); s.tc = tiroApi(T["fgm"], T["fga"], T["fgp"]); s.t2 = tiroApi(T["p2m"], T["p2a"], T["p2p"]);
            s.t3 = tiroApi(T["p3m"], T["p3a"], T["p3p"]); s.tl = tiroApi(T["p1m"], T["p1a"], T["p1p"]);
            s.reb = T["rt"].w(); s.ast = T["assist"].w(); s.rob = T["st"].w(); s.per = T["to"].w(); s.tap = T["bs"].w();
            s.fal = T["pf"].w(); s.val = T["val"].w(); s.ok = true;
        }
    }
    return true;
}
static ws sinSufijo(const ws& n) { size_t p = n.find_last_of(L'.'); return p == ws::npos ? n : n.substr(0, p); }
// 1 = local, 2 = visitante, 0 = ninguno. Campo de nombre: "EQUIPO LOC", "NOMB EQUI VIS", o cuyo texto sea "EQUIPO LOCAL"/"EQUIPO VISITANTE"
static int ladoNombre(const ws& nombre, const ws& contenido) {
    ws u = upper(sinSufijo(nombre)), c = upper(contenido);
    bool loc = u.find(L"LOC") != ws::npos, vis = u.find(L"VIS") != ws::npos;
    if (u.find(L"EQUI") != ws::npos && (loc || vis)) return loc ? 1 : 2;
    if (c == L"EQUIPO LOCAL") return 1;
    if (c == L"EQUIPO VISITANTE") return 2;
    return 0;
}
static int ladoEscudo(const ws& nombre) {
    ws u = upper(sinSufijo(nombre));
    if (u.find(L"ESCUDO") == ws::npos && u.find(L"LOGO") == ws::npos) return 0;
    if (u.find(L"LOC") != ws::npos) return 1;
    if (u.find(L"VIS") != ws::npos) return 2;
    return 0;
}
// Campos de datos generales del partido (MATCH ID y similares), reconocidos por el nombre del campo
static bool valorDato(const ws& nombre, const Partido& m, ws& out) {
    ws u = upper(sinSufijo(nombre));
    auto has = [&](const wchar_t* k) { return u.find(k) != ws::npos; };
    if (has(L"EQUI") || has(L"CABECERA")) return false;
    if (has(L"PABELL") || has(L"PISTA") || has(L"RECINTO")) {
        out = upper(m.pabellon);
        if (has(L"CIUDAD") && !m.ciudad.empty()) out += L" · " + upper(m.ciudad);
        return !out.empty();
    }
    if (has(L"CIUDAD") || has(L"LOCALIDAD")) { out = upper(m.ciudad); return !out.empty(); }
    if (has(L"JORNADA")) {
        if (m.jornada.empty()) return false;
        out = (has(L"NUM") || has(L"Nº")) ? m.jornada : L"JORNADA " + m.jornada;
        return true;
    }
    if (has(L"FECHA")) { out = m.fecha; return !out.empty(); }
    if (has(L"HORA")) { out = m.hora; return !out.empty(); }
    if (has(L"TEMPORADA")) { out = m.temporada; return !out.empty(); }
    if (has(L"COMPETICION") || has(L"LIGA")) { out = upper(m.liga); return !out.empty(); }
    return false;
}
static bool inicializarDatos() {
    if (!leerWeb(g_silenciar)) return false;
    VmixConn v; ws err; s8 x;
    int port = _wtoi(getText(hPort).c_str());
    if (!v.open(getText(hHost), port ? port : 8099, err)) { log(err); return false; }
    bool okx = v.xml(x);
    v.close();
    if (!okx) { log(L"No se pudo leer el proyecto de vMix (comando XML)."); return false; }
    const Equipo& L = g_partido.local; const Equipo& V = g_partido.visitante;
    { static ws cacheUrl, cacheJor;   // la jornada no cambia: no se vuelve a bajar el calendario en cada actualizacion
      if (cacheUrl != g_url || cacheJor.empty()) { cacheJor = buscarJornada(g_html8, g_url, g_partido); cacheUrl = g_url; }
      g_partido.jornada = cacheJor; }
    if (g_partido.jornada.empty() && !g_silenciar) log(L"AVISO: no se ha podido averiguar la jornada en el calendario de la FEB.");
    ws escL = escudoLocal(L.logoId), escV = escudoLocal(V.logoId);
    ws resumen = L.nombre + L"  vs  " + V.nombre + L"\r\n\r\n";
    int total = 0;
    for (auto& in : parsearEntradas(x)) {
        Envios e; ws campos;
        for (auto& tv : in.textosVal) {
            int s = ladoNombre(tv.first, tv.second);
            if (!s) continue;
            e.push_back({ sinSufijo(tv.first), upper(s == 1 ? L.nombre : V.nombre) });
            campos += (campos.empty() ? L"" : L", ") + sinSufijo(tv.first);
        }
        for (auto& tv : in.textosVal) {
            ws val; if (ladoNombre(tv.first, tv.second) || !valorDato(tv.first, g_partido, val)) continue;
            e.push_back({ sinSufijo(tv.first), val });
            campos += (campos.empty() ? L"" : L", ") + sinSufijo(tv.first);
        }
        for (auto& im : in.imagenes) {
            int s = ladoEscudo(im);
            ws f = s == 1 ? escL : s == 2 ? escV : ws();
            if (!s || f.empty()) continue;
            e.push_back({ L"@" + sinSufijo(im), f });
            campos += (campos.empty() ? L"" : L", ") + sinSufijo(im) + L" (escudo)";
        }
        if (e.empty()) continue;
        ws sel = in.number;
        if (enviarA(sel, e, {})) total++;
        resumen += in.number + L" - " + in.title + L":  " + campos + L"\r\n";
    }
    SetWindowTextW(hPrevI, resumen.c_str());
    if (!g_silenciar) log(total ? L"Datos inicializados en " + std::to_wstring(total) + L" grafismo(s)." : L"No hay grafismos con campos de equipo (EQUIPO LOC/VIS, NOMB EQUI..., ESCUDO LOC/VIS).");
    return total > 0;
}
// Rellena cada lista desplegable con las entradas del proyecto que contienen los campos de su grafismo
static void detectarEntradas() {
    VmixConn v; ws err; s8 x;
    int port = _wtoi(getText(hPort).c_str());
    if (!v.open(getText(hHost), port ? port : 8099, err)) { log(err); return; }
    bool okx = v.xml(x);
    v.close();
    if (!okx) { log(L"No se pudo leer el proyecto de vMix (comando XML)."); return; }
    auto entradas = parsearEntradas(x);
    struct Gr { const wchar_t* nombre; HWND combo; std::vector<ws> claves; };
    Gr grs[4] = {
        { L"Parciales", hInputPc, { L"1 C LOC", L"TOTAL VIS" } },
        { L"Quintetos", hInput, { getText(hFNLoc), getText(hFNVis), getText(hFLoc), getText(hFVis) } },
        { L"Rankings", hInputRk, { L"L01 NOM", L"V12 VAL" } },
        { L"Estadisticas", hInputEst, { L"R01 LOC", L"R12 VIS" } } };
    for (auto& g : grs) {
        ws actual = getText(g.combo);
        SendMessageW(g.combo, CB_RESETCONTENT, 0, 0);
        SendMessageW(g.combo, CB_ADDSTRING, 0, (LPARAM)TODAS);
        int n = 0;
        for (auto& in : entradas) {
            if (!tieneCampo(in, g.claves)) continue;
            ws it = in.number + L" - " + in.title;
            SendMessageW(g.combo, CB_ADDSTRING, 0, (LPARAM)it.c_str());
            n++;
        }
        SetWindowTextW(g.combo, actual.c_str());
        log(ws(g.nombre) + (n ? L": detectadas " + std::to_wstring(n) + L" entrada(s) con el grafismo."
                              : L": no hay entradas con los campos de ese grafismo."));
    }
}

// Parciales automaticos: cada lectura de la web guarda los cuartos ya terminados (los anteriores al cuarto en juego; todos si
// el partido ha acabado). Si cambia el partido (otra URL) se borran los de antes. Si hay cambios y "Enviar a vMix al leer" esta activo, reenvia.
static void autoGuardarCuartos() {
    ws id; { size_t e = g_url.size(); while (e > 0 && !iswdigit(g_url[e - 1])) e--; size_t b = e; while (b > 0 && iswdigit(g_url[b - 1])) b--; id = g_url.substr(b, e - b); }
    bool cambio = false;
    if (!id.empty() && g_qPartido != id) {
        for (int i = 0; i < 4; i++) { if (!g_qL[i].empty() || !g_qV[i].empty()) cambio = true; g_qL[i].clear(); g_qV[i].clear(); }
        g_qPartido = id; WritePrivateProfileStringW(L"parciales", L"partido", id.c_str(), iniPath().c_str());
    }
    const auto& pl = g_partido.local.parciales; const auto& pv = g_partido.visitante.parciales;
    for (int i = 0; i < 4 && i < (int)pl.size() && i < (int)pv.size(); i++) {
        if (i + 1 >= g_partido.cuarto || pl[i].empty() || pv[i].empty()) continue;   // cuarto en juego: aun no es definitivo
        if (g_qL[i] != pl[i] || g_qV[i] != pv[i]) {
            g_qL[i] = pl[i]; g_qV[i] = pv[i]; cambio = true;
            log(L"Cuarto " + std::to_wstring(i + 1) + L" terminado: " + pl[i] + L" - " + pv[i]);
        }
    }
    if (!cambio) return;
    guardarCuartos(); actualizarPreviaP();
    if (hAuto && SendMessageW(hAuto, BM_GETCHECK, 0, 0) == BST_CHECKED) enviarParciales();
}
static void actualizarTitulo() {   // el titulo avisa cuando el partido esta en juego
    ws t = ws(APP_NAME_WSTR) + L"  v" + APP_VER_WSTR;
    if (g_tiene && g_partido.enVivo) t += L"   \u25CF EN DIRECTO  " + g_partido.reloj;
    SetWindowTextW(GetParent(hUrl), t.c_str());
}
static bool leerWeb(bool silencio) {
    ws url = getText(hUrl);
    if (url.empty()) { log(L"Introduce la URL del partido."); return false; }
    if (!silencio) log(L"Leyendo " + url + L" ...");
    SetCursor(LoadCursor(nullptr, IDC_WAIT));
    s8 html; ws err;
    if (!descargar(url, html, err)) { log(L"ERROR: " + err); return false; }
    Partido p;
    if (!parsear(html, p, err)) { log(L"ERROR: " + err); return false; }
    if (p.local.jugadores.empty() || p.visitante.jugadores.empty()) {   // partido en juego: la ficha estatica aun no trae datos
        ws e2;
        if (rellenarDesdeApi(html, url, p, e2)) { if (!silencio) log(L"Datos en directo (estadisticas en vivo de la FEB)."); }
        else if (!silencio) log(L"AVISO: sin datos en directo: " + e2);
    }
    g_partido = p; g_tiene = true; g_html8 = html; g_url = url;
    actualizarPrevia(); actualizarTitulo(); autoGuardarCuartos(); actualizarPreviaP();
    if (silencio) return true;
    log(L"OK: " + p.local.nombre + L" (" + std::to_wstring(p.local.quinteto.size()) + L" titulares, " + std::to_wstring(p.local.jugadores.size()) +
        L" jugadores) vs " + p.visitante.nombre + L" (" + std::to_wstring(p.visitante.quinteto.size()) + L" titulares, " +
        std::to_wstring(p.visitante.jugadores.size()) + L" jugadores)");
    if (p.local.quinteto.size() != 5 || p.visitante.quinteto.size() != 5)
        log(L"AVISO: no hay 5 titulares en alguno de los equipos (acta incompleta o aun sin publicar).");
    if (p.local.jugadores.empty() || p.visitante.jugadores.empty())
        log(L"AVISO: la web aun no publica las tablas de jugadores (el acta no esta abierta). Valen INICIALIZAR DATOS y PARCIALES; quintetos, rankings y estadisticas requieren acta.");
    guardarIni();
    return true;
}

// leer = true: vuelve a leer la web justo antes de enviar (los botones "Enviar" siempre lo hacen)
static void enviarPestanaActiva(bool leer = false, bool silencio = false) {
    if (leer && g_tab != 4 && !leerWeb(silencio)) return;   // (INICIALIZAR DATOS ya lee la web por su cuenta)
    if (g_tab == 0) enviarQuintetos(); else if (g_tab == 1) enviarRankings(); else if (g_tab == 3) enviarParciales(); else if (g_tab == 4) inicializarDatos(); else enviarEstadisticas();
}


// ------------------------------------------------------------------ tipografia Ciutadella
// Los GT Title usan Ciutadella: si el equipo no la tiene, se instala (solo para el usuario actual, sin permisos de administrador)
// desde la carpeta "fuentes" junto al exe. Las fuentes llevan licencia comercial (Emtype): no se suben al repositorio.
static int CALLBACK _hayFuente2(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM l) { *(bool*)l = true; return 0; }
static bool fuenteInstalada(const wchar_t* cara) {
    HDC dc = GetDC(nullptr); bool ok = false;
    EnumFontFamiliesW(dc, cara, _hayFuente2, (LPARAM)&ok);
    ReleaseDC(nullptr, dc);
    return ok;
}
static ws g_msgFuentes;
// devuelve cuantas fuentes se han instalado (0 = ya estaban o no hay carpeta)
static int asegurarFuentes() {
    static const wchar_t* caras[] = { L"Ciutadella Light", L"Ciutadella Regular", L"Ciutadella Medium", L"Ciutadella SemiBold", L"Ciutadella Bold" };
    bool falta = false;
    for (auto c : caras) if (!fuenteInstalada(c)) falta = true;
    if (!falta) return 0;
    ws src = exeDir() + L"fuentes\\";
    wchar_t la[MAX_PATH]; if (!GetEnvironmentVariableW(L"LOCALAPPDATA", la, MAX_PATH)) return 0;
    ws dst = ws(la) + L"\\Microsoft\\Windows\\Fonts\\";
    SHCreateDirectoryExW(nullptr, dst.c_str(), nullptr);
    HKEY k = nullptr;
    RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows NT\\CurrentVersion\\Fonts", 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr);
    WIN32_FIND_DATAW fd; int n = 0;
    HANDLE f = FindFirstFileW((src + L"*.otf").c_str(), &fd);
    if (f != INVALID_HANDLE_VALUE) {
        do {
            ws base = fd.cFileName; base = base.substr(0, base.size() - 4);          // "Ciutadella-BoldItalic"
            ws destino = dst + fd.cFileName;
            if (!CopyFileW((src + fd.cFileName).c_str(), destino.c_str(), FALSE)) continue;
            ws nom;                                                                  // "Ciutadella Bold Italic"
            for (wchar_t ch : base) { if (ch == L'-') nom += L' '; else { if (iswupper(ch) && !nom.empty() && nom.back() != L' ') nom += L' '; nom += ch; } }
            ws val = nom + L" (OpenType)";
            if (k) RegSetValueExW(k, val.c_str(), 0, REG_SZ, (const BYTE*)destino.c_str(), (DWORD)((destino.size() + 1) * sizeof(wchar_t)));
            AddFontResourceW(destino.c_str());
            n++;
        } while (FindNextFileW(f, &fd));
        FindClose(f);
    }
    if (k) RegCloseKey(k);
    if (n) SendMessageTimeoutW(HWND_BROADCAST, WM_FONTCHANGE, 0, 0, SMTO_ABORTIFHUNG, 2000, nullptr);
    else g_msgFuentes = L"AVISO: falta la tipografia Ciutadella y no se ha encontrado la carpeta \"fuentes\" junto al programa.";
    return n;
}
static int CALLBACK _hayFuente(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM l) { *(bool*)l = true; return 0; }
static HFONT fuenteUI(bool negrita) {   // tipografia de la serie (Ciutadella); si no esta instalada, Segoe UI
    static HFONT f[2] = { nullptr, nullptr };
    if (!f[negrita]) {
        HDC dc = GetDC(nullptr); bool ok = false;
        EnumFontFamiliesW(dc, L"Ciutadella Medium", _hayFuente, (LPARAM)&ok);
        ReleaseDC(nullptr, dc);
        f[negrita] = CreateFontW(-14, 0, 0, 0, negrita ? FW_BOLD : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0,
                                 ok ? (negrita ? L"Ciutadella SemiBold" : L"Ciutadella Medium") : L"Segoe UI");
    }
    return f[negrita];
}
static HWND mk(const wchar_t* cls, const wchar_t* txt, DWORD st, int x, int y, int w, int h, HWND par, int id, DWORD ex = 0) {
    HWND c = CreateWindowExW(ex, cls, txt, WS_CHILD | WS_VISIBLE | st, x, y, w, h, par, (HMENU)(INT_PTR)id, nullptr, nullptr);
    SendMessageW(c, WM_SETFONT, (WPARAM)fuenteUI(false), TRUE);
    return c;
}
// control que pertenece a una pestana (se muestra/oculta con ella)
static HWND mkp(int pag, const wchar_t* cls, const wchar_t* txt, DWORD st, int x, int y, int w, int h, HWND par, int id, DWORD ex = 0) {
    HWND c = mk(cls, txt, st, x, y, w, h, par, id, ex);
    g_pag[pag].push_back(c);
    return c;
}
static void selTab(int n) {
    if (n < 0 || n > 4) n = 0;
    g_tab = n;
    for (int p = 0; p < 5; p++) for (HWND c : g_pag[p]) ShowWindow(c, p == n ? SW_SHOW : SW_HIDE);
    HWND par = GetParent(hUrl);
    for (int i = 0; i < 5; i++) InvalidateRect(GetDlgItem(par, ID_TAB0 + i), nullptr, TRUE);
}

// ------------------------------------------------------------------ tema claro / oscuro
static HBRUSH g_brBg = nullptr, g_brEdit = nullptr;
static const COLORREF ORANGE = RGB(255, 107, 0), GT_DARK = RGB(35, 36, 39);
static COLORREF cBg()   { return g_dark ? GT_DARK : RGB(241, 241, 239); }
static COLORREF cEdit() { return g_dark ? RGB(56, 57, 61) : RGB(255, 255, 255); }
static COLORREF cTxt()  { return g_dark ? RGB(241, 241, 239) : GT_DARK; }

static BOOL CALLBACK temaHijo(HWND c, LPARAM) {
    wchar_t cls[32]; GetClassNameW(c, cls, 32);
    const wchar_t* t = nullptr;
    if (g_dark) t = (!_wcsicmp(cls, L"Button")) ? L"DarkMode_Explorer" : L"DarkMode_CFD";
    if (!_wcsicmp(cls, L"Static")) return TRUE;
    if (!_wcsicmp(cls, L"Button")) {   // botones normales: dibujados a mano en modo oscuro (las pestanas siempre)
        int id = GetDlgCtrlID(c);
        if (id >= ID_TAB0 && id <= ID_TAB4) return TRUE;
        LONG_PTR st = GetWindowLongPtrW(c, GWL_STYLE);
        DWORD tipo = (DWORD)st & BS_TYPEMASK;
        if (tipo == BS_PUSHBUTTON || tipo == BS_OWNERDRAW) {
            SetWindowLongPtrW(c, GWL_STYLE, (st & ~(LONG_PTR)BS_TYPEMASK) | BS_OWNERDRAW);
            return TRUE;
        }
    }
    SetWindowTheme(c, t, nullptr);
    return TRUE;
}
static void aplicarTema(HWND w) {
    HBRUSH oldBg = g_brBg, oldEd = g_brEdit;
    g_brBg = CreateSolidBrush(cBg());
    g_brEdit = CreateSolidBrush(cEdit());
    BOOL d = g_dark;
    DwmSetWindowAttribute(w, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &d, sizeof(d));
    COLORREF cap = GT_DARK, capT = RGB(255, 255, 255);   // barra de titulo como la cabecera de los grafismos (Win11)
    DwmSetWindowAttribute(w, 35, &cap, sizeof(cap)); DwmSetWindowAttribute(w, 36, &capT, sizeof(capT));
    SetClassLongPtrW(w, GCLP_HBRBACKGROUND, (LONG_PTR)g_brBg);
    EnumChildWindows(w, temaHijo, 0);
    SetWindowTextW(hTema, g_dark ? L"Modo claro" : L"Modo oscuro");
    DrawMenuBar(w);   // la barra de menu cambia con el tema
    RedrawWindow(w, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
    if (oldBg) DeleteObject(oldBg);
    if (oldEd) DeleteObject(oldEd);
}

static void dibujarBoton(DRAWITEMSTRUCT* d) {
    int id = (int)d->CtlID;
    bool tab = id >= ID_TAB0 && id <= ID_TAB4;
    bool sel = tab && PAGINA[id - ID_TAB0] == g_tab;
    bool down = d->itemState & ODS_SELECTED;
    wchar_t t[64]; GetWindowTextW(d->hwndItem, t, 64);
    bool prim = !tab && (id == ID_BTN_NUEVA || !wcsncmp(t, L"Enviar", 6));
    COLORREF fondo, texto, borde;
    if (tab) {
        fondo = sel ? (g_dark ? RGB(56, 57, 61) : RGB(255, 255, 255)) : (g_dark ? RGB(45, 46, 50) : RGB(222, 223, 223));
        texto = cTxt(); borde = g_dark ? RGB(85, 86, 90) : RGB(200, 200, 198);
    } else if (prim) {
        fondo = down ? RGB(210, 85, 0) : ORANGE; texto = RGB(255, 255, 255); borde = fondo;
    } else {
        fondo = down ? RGB(70, 71, 75) : (g_dark ? RGB(76, 77, 81) : GT_DARK); texto = RGB(255, 255, 255); borde = fondo;
    }
    HBRUSH b = CreateSolidBrush(fondo); FillRect(d->hDC, &d->rcItem, b); DeleteObject(b);
    HBRUSH fr = CreateSolidBrush(borde); FrameRect(d->hDC, &d->rcItem, fr); DeleteObject(fr);
    if (sel) { RECT o = d->rcItem; o.bottom = o.top + 4; HBRUSH ob = CreateSolidBrush(ORANGE); FillRect(d->hDC, &o, ob); DeleteObject(ob); }
    SetBkMode(d->hDC, TRANSPARENT); SetTextColor(d->hDC, texto);
    HGDIOBJ old = SelectObject(d->hDC, fuenteUI(sel || prim));
    DrawTextW(d->hDC, t, -1, &d->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(d->hDC, old);
    if (!tab && (d->itemState & ODS_FOCUS)) { RECT r = d->rcItem; InflateRect(&r, -3, -3); DrawFocusRect(d->hDC, &r); }
}

// --------------------------------------------------------------------- splash
struct Splash { HWND wnd, bar, status; HBRUSH bg; HFONT fTitulo, fPeq; };

static LRESULT CALLBACK SplashProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_ERASEBKGND) {   // el pincel de la clase solo vale para la 1a ventana: cada splash pinta con el suyo (arranque y cierre iguales)
        HBRUSH b = (HBRUSH)GetWindowLongPtrW(h, GWLP_USERDATA);
        RECT rc; GetClientRect(h, &rc);
        if (b) { FillRect((HDC)w, &rc, b); return 1; }
    }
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
    s.bg = CreateSolidBrush(GT_DARK);
    bool cd = false; { HDC dc = GetDC(nullptr); EnumFontFamiliesW(dc, L"Ciutadella Medium", _hayFuente, (LPARAM)&cd); ReleaseDC(nullptr, dc); }   // tipografia de la serie
    s.fTitulo = CreateFontW(-34, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, cd ? L"Ciutadella Bold" : L"Segoe UI");
    s.fPeq = CreateFontW(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, cd ? L"Ciutadella Medium" : L"Segoe UI");
    WNDCLASSW wc = {};
    wc.lpfnWndProc = SplashProc; wc.hInstance = hi; wc.hbrBackground = s.bg;
    wc.hCursor = LoadCursor(nullptr, IDC_WAIT);
    wc.lpszClassName = L"DatosFEBSplash";
    RegisterClassW(&wc);
    const int W = 460, H = 340;
    int x = (GetSystemMetrics(SM_CXSCREEN) - W) / 2, y = (GetSystemMetrics(SM_CYSCREEN) - H) / 2;
    s.wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"DatosFEBSplash", L"", WS_POPUP | WS_BORDER | WS_VISIBLE,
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
    lbl(L"DATOS FEB", 162, 40, s.fTitulo, SS_CENTER);
    lbl(L"datos de la FEB para vMix (GT Title por TCP)", 208, 22, s.fPeq, SS_CENTER);
    lbl(L"Versión " APP_VER_WSTR, 232, 22, s.fPeq, SS_CENTER);
    s.status = lbl(L"", 272, 22, s.fPeq, SS_LEFT);
    s.bar = CreateWindowW(PROGRESS_CLASSW, L"", WS_CHILD | WS_VISIBLE | PBS_SMOOTH, 20, 300, W - 42, 18, s.wnd, nullptr, hi, nullptr);
    SendMessageW(s.bar, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
    SendMessageW(s.bar, PBM_SETBARCOLOR, 0, ORANGE);
    SendMessageW(s.bar, PBM_SETBKCOLOR, 0, RGB(70, 71, 75));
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

// ------------------------------------------------------------------ acerca de + licencia
static const wchar_t* WEB_ARPAMEDIA = L"https://www.arpamedia.es";
static const wchar_t* TXT_LICENCIA =
    L"LICENCIA DE USO Y DISTRIBUCIÓN LIBRE, SIN MODIFICACIÓN NI VENTA\r\n\r\n"
    L"Copyright © 2026 Arpamedia Broadcast Service, S.L. Todos los derechos reservados.\r\n\r\n"
    L"DATOS FEB (el \"Programa\") se ofrece de forma gratuita. Se permite usarlo y redistribuir copias exactas e íntegras del mismo, sin coste, con estas condiciones:\r\n\r\n"
    L"1. NO MODIFICACIÓN. No está permitido modificar el Programa, su código, sus recursos ni sus grafismos, ni crear obras derivadas, ni descompilarlo, desensamblarlo o aplicarle ingeniería inversa, salvo en lo que la ley permita expresamente.\r\n\r\n"
    L"2. NO VENTA. No está permitido vender, alquilar, sublicenciar ni cobrar por el Programa o por su distribución, ni incluirlo en un producto o servicio de pago.\r\n\r\n"
    L"3. ATRIBUCIÓN. Toda copia debe conservar este aviso de licencia y la mención a Arpamedia Broadcast Service, S.L.\r\n\r\n"
    L"4. DATOS Y MARCAS. Los datos, nombres, escudos y fotografías que el Programa lee de la web de la FEB pertenecen a sus titulares; el Programa no está afiliado ni respaldado por la FEB. La tipografía Ciutadella tiene su propia licencia.\r\n\r\n"
    L"5. SIN GARANTÍA. El Programa se entrega \"tal cual\", sin garantía de ningún tipo. En ningún caso Arpamedia Broadcast Service, S.L. será responsable de los daños derivados de su uso.\r\n\r\n"
    L"6. Cualquier uso distinto de los anteriores requiere autorización escrita de Arpamedia Broadcast Service, S.L.";

struct AcercaDat { HBRUSH bg, ed; HFONT fT, fN, fB, fL; bool fin; };
static LRESULT CALLBACK AcercaProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    AcercaDat* a = (AcercaDat*)GetWindowLongPtrW(h, GWLP_USERDATA);
    switch (m) {
    case WM_ERASEBKGND: { if (!a) break; RECT rc; GetClientRect(h, &rc); FillRect((HDC)w, &rc, a->bg); return 1; }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: {
        if (!a) break;
        HDC dc = (HDC)w; int id = GetDlgCtrlID((HWND)l);
        SetBkMode(dc, id == 11 ? OPAQUE : TRANSPARENT);
        if (id == 11) { SetTextColor(dc, RGB(241, 241, 239)); SetBkColor(dc, RGB(45, 46, 50)); return (LRESULT)a->ed; }
        SetTextColor(dc, id == 10 ? ORANGE : RGB(255, 255, 255));
        return (LRESULT)a->bg;
    }
    case WM_SETCURSOR:
        if ((HWND)w == GetDlgItem(h, 10)) { SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE; }
        break;
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)l;
        HBRUSH b = CreateSolidBrush((d->itemState & ODS_SELECTED) ? RGB(210, 85, 0) : ORANGE); FillRect(d->hDC, &d->rcItem, b); DeleteObject(b);
        SetBkMode(d->hDC, TRANSPARENT); SetTextColor(d->hDC, RGB(255, 255, 255));
        HGDIOBJ o = SelectObject(d->hDC, a->fB); DrawTextW(d->hDC, L"Cerrar", -1, &d->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE); SelectObject(d->hDC, o);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(w) == 10) { ShellExecuteW(h, L"open", WEB_ARPAMEDIA, nullptr, nullptr, SW_SHOWNORMAL); return 0; }
        if (LOWORD(w) == 12 || LOWORD(w) == IDCANCEL) { DestroyWindow(h); return 0; }
        break;
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY: if (a) a->fin = true; return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void acercaDe(HWND owner) {
    HINSTANCE hi = GetModuleHandleW(nullptr);
    AcercaDat a = {};
    a.bg = CreateSolidBrush(GT_DARK); a.ed = CreateSolidBrush(RGB(45, 46, 50));
    bool cd = false; { HDC dc = GetDC(nullptr); EnumFontFamiliesW(dc, L"Ciutadella Medium", _hayFuente, (LPARAM)&cd); ReleaseDC(nullptr, dc); }
    auto fnt = [&](int hh, int peso, const wchar_t* ciu, bool sub) { return CreateFontW(-hh, 0, 0, 0, peso, 0, sub, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, cd ? ciu : L"Segoe UI"); };
    a.fT = fnt(30, FW_BOLD, L"Ciutadella Bold", false); a.fN = fnt(16, FW_NORMAL, L"Ciutadella Medium", false);
    a.fB = fnt(16, FW_BOLD, L"Ciutadella SemiBold", false); a.fL = fnt(16, FW_NORMAL, L"Ciutadella Medium", true);
    WNDCLASSW wc = {}; wc.lpfnWndProc = AcercaProc; wc.hInstance = hi; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.lpszClassName = L"DatosFEBAcerca";
    RegisterClassW(&wc);   // si ya esta registrada, falla sin problema
    const int W = 520, H = 600;
    RECT r = { 0, 0, W, H }; AdjustWindowRect(&r, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE);
    RECT o; GetWindowRect(owner, &o);
    int x = o.left + ((o.right - o.left) - (r.right - r.left)) / 2, y = o.top + ((o.bottom - o.top) - (r.bottom - r.top)) / 2;
    HWND d = CreateWindowExW(WS_EX_DLGMODALFRAME, L"DatosFEBAcerca", L"Acerca de DATOS FEB", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                             x, y, r.right - r.left, r.bottom - r.top, owner, nullptr, hi, nullptr);
    SetWindowLongPtrW(d, GWLP_USERDATA, (LONG_PTR)&a);
    BOOL on = TRUE; DwmSetWindowAttribute(d, 20, &on, sizeof(on));
    COLORREF cap = GT_DARK, capT = RGB(255, 255, 255); DwmSetWindowAttribute(d, 35, &cap, sizeof(cap)); DwmSetWindowAttribute(d, 36, &capT, sizeof(capT));
    auto st = [&](const wchar_t* t, int yy, int hh, HFONT f, DWORD est, int id) {
        HWND c = CreateWindowW(L"STATIC", t, WS_CHILD | WS_VISIBLE | est, 20, yy, W - 40, hh, d, (HMENU)(INT_PTR)id, hi, nullptr);
        SendMessageW(c, WM_SETFONT, (WPARAM)f, TRUE); return c;
    };
    HWND logo = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_BITMAP, (W - 128) / 2, 14, 128, 128, d, nullptr, hi, nullptr);
    HANDLE bmp = LoadImageW(hi, MAKEINTRESOURCEW(101), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);
    if (bmp) SendMessageW(logo, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)bmp);
    st(L"DATOS FEB", 148, 38, a.fT, SS_CENTER, 0);
    st((ws(L"Versión ") + APP_VER_WSTR).c_str(), 188, 22, a.fN, SS_CENTER, 0);
    st(L"Creado por Arpamedia Broadcast Service, S.L.", 218, 22, a.fB, SS_CENTER, 0);
    st(WEB_ARPAMEDIA, 244, 22, a.fL, SS_CENTER | SS_NOTIFY, 10);
    HWND ed = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY, 20, 284, W - 40, 256, d, (HMENU)11, hi, nullptr);
    SendMessageW(ed, WM_SETFONT, (WPARAM)a.fN, TRUE);
    SendMessageW(ed, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(10, 14));
    SetWindowTextW(ed, TXT_LICENCIA);   // el texto va despues de los margenes para que el ajuste de linea los respete
    SendMessageW(ed, EM_SETSEL, 0, 0);
    HWND bt = CreateWindowW(L"BUTTON", L"Cerrar", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, (W - 110) / 2, 553, 110, 34, d, (HMENU)12, hi, nullptr);
    SendMessageW(bt, WM_SETFONT, (WPARAM)a.fB, TRUE);
    EnableWindow(owner, FALSE);
    ShowWindow(d, SW_SHOW); SetForegroundWindow(d); SetFocus(bt);
    MSG msg;
    while (!a.fin && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && (msg.wParam == VK_ESCAPE || msg.wParam == VK_RETURN) && msg.hwnd != ed) { DestroyWindow(d); continue; }
        TranslateMessage(&msg); DispatchMessageW(&msg);
    }
    EnableWindow(owner, TRUE); SetForegroundWindow(owner);
    if (bmp) DeleteObject(bmp);
    DeleteObject(a.bg); DeleteObject(a.ed); DeleteObject(a.fT); DeleteObject(a.fN); DeleteObject(a.fB); DeleteObject(a.fL);
}

// ------------------------------------------------------------------ actualizaciones automaticas (carpeta de Drive)
// En la carpeta (publica) de Drive esta el archivo DATOSFEB.exe (sin version en el nombre; se sustituye por la nueva).
// El programa lo descarga junto a si mismo como .new, lee su version y, si es mayor que la suya, muestra el boton "Nueva version".
// Al pulsarlo se sustituye a si mismo por ese exe (comprobando antes que es un DATOS FEB con esa version) y se reinicia.
#ifndef UPD_LISTA_URL   // (las pruebas internas redefinen estas dos direcciones con /D)
#define UPD_LISTA_URL L"https://drive.google.com/embeddedfolderview?id=1SSg-SHzbW1Mr31PL8JxiziEN65t6ajge"
#define UPD_DESCARGA_URL L"https://drive.usercontent.google.com/download?export=download&confirm=t&id="
#endif
#define WM_APP_NUEVAVER (WM_APP + 1)
#define WM_APP_ACTLISTA (WM_APP + 2)
static ws g_upVer, g_upErr;
static volatile LONG g_upBusy = 0;

static ws exePath() { wchar_t p[MAX_PATH]; GetModuleFileNameW(nullptr, p, MAX_PATH); return p; }
static bool parseVer(const ws& s, int v[3]) { v[0] = v[1] = v[2] = 0; return swscanf_s(s.c_str(), L"%d.%d.%d", &v[0], &v[1], &v[2]) >= 2; }
static int cmpVer(const ws& a, const ws& b) {
    int x[3], y[3]; parseVer(a, x); parseVer(b, y);
    for (int i = 0; i < 3; i++) if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
    return 0;
}
// id del archivo DATOSFEB.exe dentro de la carpeta
static bool buscarArchivo(ws& id, ws& err) {
    s8 html;
    if (!descargar(UPD_LISTA_URL, html, err)) return false;
    ws h = fromUtf8(html), hl = lower(h);
    id.clear();
    // el id del archivo es el "id=\"entry-<id>\"" o "/file/d/<id>/" anterior mas cercano al nombre (no confundir con la clase "flip-entry-title")
    for (size_t k = hl.find(L"datosfeb.exe"); k != ws::npos && id.empty(); k = hl.find(L"datosfeb.exe", k + 12)) {
        wchar_t sig = k + 12 < hl.size() ? hl[k + 12] : 0;
        if (iswalnum(sig) || sig == L'.' || sig == L'_' || sig == L'-') continue;   // "datosfeb.exe.txt", etc.
        size_t e1 = hl.rfind(L"id=\"entry-", k), e2 = hl.rfind(L"/file/d/", k);
        size_t a;
        if (e1 != ws::npos && (e2 == ws::npos || e1 > e2)) a = e1 + 10; else if (e2 != ws::npos) a = e2 + 8; else continue;
        size_t b = a; while (b < h.size() && (iswalnum(h[b]) || h[b] == L'_' || h[b] == L'-')) b++;
        if (b - a >= 20) id = h.substr(a, b - a);   // si no, no parece un id de Drive
    }
    if (id.empty()) err = L"no hay ningún DATOSFEB.exe en la carpeta (listado de " + std::to_wstring(html.size()) + L" bytes)";
    return !id.empty();
}
static ws versionDeExe(const ws& f, ws& producto) {
    DWORD z = 0, n = GetFileVersionInfoSizeW(f.c_str(), &z); if (!n) return L"";
    std::vector<BYTE> b(n); if (!GetFileVersionInfoW(f.c_str(), 0, n, b.data())) return L"";
    VS_FIXEDFILEINFO* fi = nullptr; UINT u = 0; ws r;
    if (VerQueryValueW(b.data(), L"\\", (LPVOID*)&fi, &u) && fi)
        r = std::to_wstring(HIWORD(fi->dwFileVersionMS)) + L"." + std::to_wstring(LOWORD(fi->dwFileVersionMS)) + L"." + std::to_wstring(HIWORD(fi->dwFileVersionLS));
    wchar_t* pn = nullptr; if (VerQueryValueW(b.data(), L"\\StringFileInfo\\0c0a04b0\\ProductName", (LPVOID*)&pn, &u) && pn) producto = pn;
    return r;
}
// firma Authenticode valida (sin consultar revocaciones por red)
static bool firmaValida(const ws& f) {
    WINTRUST_FILE_INFO fi = {}; fi.cbStruct = sizeof(fi); fi.pcwszFilePath = f.c_str();
    GUID g = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    WINTRUST_DATA wd = {}; wd.cbStruct = sizeof(wd); wd.dwUIChoice = WTD_UI_NONE; wd.fdwRevocationChecks = WTD_REVOKE_NONE;
    wd.dwUnionChoice = WTD_CHOICE_FILE; wd.pFile = &fi; wd.dwStateAction = WTD_STATEACTION_VERIFY;
    LONG r = WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &g, &wd);
    wd.dwStateAction = WTD_STATEACTION_CLOSE; WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &g, &wd);
    return r == ERROR_SUCCESS;
}
// descarga el exe de Drive a <exe>.new y comprueba que es un DATOS FEB; ver = su version
static bool descargarYValidar(const ws& id, ws& ver, ws& err) {
    s8 bin;
    if (!descargar(ws(UPD_DESCARGA_URL) + id, bin, err)) return false;
    if (bin.size() < 100000 || bin[0] != 'M' || bin[1] != 'Z') { err = L"el archivo descargado no es un programa válido"; return false; }
    ws tmp = exePath() + L".new"; FILE* f = nullptr; _wfopen_s(&f, tmp.c_str(), L"wb");
    if (!f) { err = L"no se puede escribir junto al programa (carpeta protegida)"; return false; }
    bool w = fwrite(bin.data(), 1, bin.size(), f) == bin.size(); fclose(f);
    ws prod; ver = versionDeExe(tmp, prod);
    if (!w) err = L"error al guardar la descarga";
    else if (ver.empty() || prod != L"DATOS FEB") err = L"el archivo descargado no es DATOS FEB";
    else return true;
    DeleteFileW(tmp.c_str());
    return false;
}
// segundo plano: baja DATOSFEB.exe de Drive; si es mas nuevo que este programa lo deja como .new y avisa al boton
static DWORD WINAPI hiloBuscar(LPVOID p) {
    ws tmp = exePath() + L".new";
    if (!g_upVer.empty() && GetFileAttributesW(tmp.c_str()) != INVALID_FILE_ATTRIBUTES) PostMessageW((HWND)p, WM_APP_NUEVAVER, 0, 0);   // ya descargada
    else {
        ws id, v, e;
        if (buscarArchivo(id, e) && descargarYValidar(id, v, e)) {
            if (cmpVer(v, APP_VER_WSTR) > 0) { g_upVer = v; PostMessageW((HWND)p, WM_APP_NUEVAVER, 0, 0); }
            else DeleteFileW(tmp.c_str());
        }
    }
    InterlockedExchange(&g_upBusy, 0);
    return 0;
}
static void buscarActualizacionAsync(HWND h) { if (InterlockedCompareExchange(&g_upBusy, 1, 0) == 0) CloseHandle(CreateThread(nullptr, 0, hiloBuscar, h, 0, nullptr)); }
// sustituye el exe en ejecucion (Windows permite renombrarlo), lo arranca y devuelve true si hay que cerrar esta instancia
static bool instalarYReiniciar() {
    ws exe = exePath(), nue = exe + L".new", vie = exe + L".old";
    { ws prod, vv = versionDeExe(nue, prod); if (vv != g_upVer || prod != L"DATOS FEB") { g_upErr = L"no se encuentra la descarga de la nueva versión"; DeleteFileW(nue.c_str()); g_upVer.clear(); return false; } }
    // si este programa esta firmado, la actualizacion tambien tiene que estarlo (una descarga manipulada no se instala)
    if (firmaValida(exe) && !firmaValida(nue)) { g_upErr = L"la nueva versión no tiene una firma digital válida"; DeleteFileW(nue.c_str()); g_upVer.clear(); return false; }
    DeleteFileW(vie.c_str());
    if (!MoveFileW(exe.c_str(), vie.c_str())) { g_upErr = L"no se puede reemplazar el programa (carpeta protegida)"; DeleteFileW(nue.c_str()); return false; }
    if (!MoveFileW(nue.c_str(), exe.c_str())) { MoveFileW(vie.c_str(), exe.c_str()); g_upErr = L"no se puede colocar la nueva versión"; return false; }
    STARTUPINFOW si = { sizeof(si) }; PROCESS_INFORMATION pi = {};
    ws cmd = L"\"" + exe + L"\""; ws dir = exeDir();
    if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi)) { g_upErr = L"la nueva versión está instalada pero no se pudo reiniciar; ábrela de nuevo"; return false; }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return true;
}

// ---- barra de menu oscura (mensajes no documentados de uxtheme, los usa el propio Explorer): sin esto la barra "Acerca de" sale blanca en modo oscuro
#define WM_UAHDRAWMENU     0x0091
#define WM_UAHDRAWMENUITEM 0x0092
struct UAHMENU { HMENU hmenu; HDC hdc; DWORD dwFlags; };
struct UAHDRAWMENUITEM { DRAWITEMSTRUCT dis; UAHMENU um; int iPosition; };
static RECT barraMenuRect(HWND h) {
    MENUBARINFO mbi = { sizeof(mbi) }; GetMenuBarInfo(h, OBJID_MENU, 0, &mbi);
    RECT wr; GetWindowRect(h, &wr); RECT rc = mbi.rcBar; OffsetRect(&rc, -wr.left, -wr.top); return rc;
}
static void lineaBajoMenu(HWND h) {   // la linea clara de 1 px que el sistema pinta justo debajo de la barra
    RECT cl; GetClientRect(h, &cl); MapWindowPoints(h, nullptr, (POINT*)&cl, 2);
    RECT wr; GetWindowRect(h, &wr); OffsetRect(&cl, -wr.left, -wr.top);
    RECT ln = cl; ln.bottom = ln.top; ln.top--;
    HDC dc = GetWindowDC(h); HBRUSH b = CreateSolidBrush(GT_DARK); FillRect(dc, &ln, b); DeleteObject(b); ReleaseDC(h, dc);
}

static const wchar_t* FEB_RESULTADOS = L"https://www.feb.es/competiciones/resultados/primerafeb/1/";
static HFONT fuenteLink() {   // como fuenteUI pero subrayada (enlace)
    static HFONT f = nullptr;
    if (!f) {
        HDC dc = GetDC(nullptr); bool ok = false; EnumFontFamiliesW(dc, L"Ciutadella Medium", _hayFuente, (LPARAM)&ok); ReleaseDC(nullptr, dc);
        f = CreateFontW(-14, 0, 0, 0, FW_NORMAL, 0, 1, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, ok ? L"Ciutadella Medium" : L"Segoe UI");
    }
    return f;
}

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_SETCURSOR:
        if ((HWND)w == hLinkFeb) { SetCursor(LoadCursor(nullptr, IDC_HAND)); return TRUE; }
        break;
    case WM_UAHDRAWMENU:
        if (!g_dark) break;
        { UAHMENU* u = (UAHMENU*)l; RECT rc = barraMenuRect(h); HBRUSH b = CreateSolidBrush(GT_DARK); FillRect(u->hdc, &rc, b); DeleteObject(b); }
        return TRUE;
    case WM_UAHDRAWMENUITEM:
        if (!g_dark) break;
        {
            UAHDRAWMENUITEM* u = (UAHDRAWMENUITEM*)l;
            bool activo = (u->dis.itemState & (ODS_HOTLIGHT | ODS_SELECTED)) != 0;
            HBRUSH b = CreateSolidBrush(activo ? RGB(70, 71, 75) : GT_DARK); FillRect(u->um.hdc, &u->dis.rcItem, b); DeleteObject(b);
            wchar_t t[64] = {}; GetMenuStringW(u->um.hmenu, u->iPosition, t, 64, MF_BYPOSITION);
            SetBkMode(u->um.hdc, TRANSPARENT); SetTextColor(u->um.hdc, RGB(255, 255, 255));
            DrawTextW(u->um.hdc, t, -1, &u->dis.rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_HIDEPREFIX);
        }
        return TRUE;
    case WM_NCPAINT: case WM_NCACTIVATE: {
        LRESULT r = DefWindowProcW(h, m, w, l);
        if (g_dark) lineaBajoMenu(h);
        return r;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)l;
        if (d->CtlType != ODT_BUTTON) break;
        dibujarBoton(d);
        return TRUE;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX: case WM_CTLCOLORBTN:
        if (g_brBg) {
            HDC dc = (HDC)w;
            bool edit = m != WM_CTLCOLORSTATIC && m != WM_CTLCOLORBTN;
            if (m == WM_CTLCOLORSTATIC) { wchar_t cls[16]; GetClassNameW((HWND)l, cls, 16); edit = !_wcsicmp(cls, L"Edit"); }   // cuadros de solo lectura
            SetTextColor(dc, (HWND)l == hLinkFeb ? ORANGE : cTxt());
            SetBkColor(dc, edit ? cEdit() : cBg());
            return (LRESULT)(edit ? g_brEdit : g_brBg);
        }
        break;
    case WM_CREATE: {
        // ---- zona comun: partido y conexion con vMix
        // ---- ayuda: donde se localiza la URL del partido (resultados de la jornada del año elegido)
        {
            HDC dc = GetDC(h); HGDIOBJ of = SelectObject(dc, fuenteUI(false));
            auto ancho = [&](const wchar_t* t) { SIZE sz = {}; GetTextExtentPoint32W(dc, t, (int)wcslen(t), &sz); return (int)sz.cx; };
            int w1 = ancho(L"Localízala en:") + 8, w2 = ancho(FEB_RESULTADOS) + 2;
            SelectObject(dc, of); ReleaseDC(h, dc);
            mk(L"STATIC", L"Localízala en:", 0, 10, 8, w1, 18, h, 0);
            hLinkFeb = mk(L"STATIC", FEB_RESULTADOS, SS_NOTIFY, 10 + w1, 8, w2, 18, h, ID_LINKFEB);
            SendMessageW(hLinkFeb, WM_SETFONT, (WPARAM)fuenteLink(), TRUE);
            hAnyo = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 10 + w1 + w2, 4, 66, 220, h, ID_ANYO);   // el año completa la direccion
            SYSTEMTIME st; GetLocalTime(&st);
            int actual = st.wYear;   // el año nuevo aparece en enero
            for (int a = actual; a >= 2015; a--) { wchar_t t[8]; swprintf_s(t, L"%d", a); SendMessageW(hAnyo, CB_ADDSTRING, 0, (LPARAM)t); }
            SendMessageW(hAnyo, CB_SETCURSEL, 0, 0);   // el primero de la lista: el año de la temporada en curso (no se muestra el futuro)
            mk(L"BUTTON", L"Ir a la web", BS_PUSHBUTTON, 540, 3, 90, 24, h, ID_BTN_IRWEB);   // a la derecha, abre la misma direccion
        }
        mk(L"STATIC", L"URL del partido FEB:", 0, 10, 30, 200, 18, h, 0);
        hNueva = mk(L"BUTTON", L"", BS_PUSHBUTTON, 440, 26, 190, 22, h, ID_BTN_NUEVA);   // aparece solo si hay una version nueva en Drive
        ShowWindow(hNueva, SW_HIDE);
        hUrl = mk(L"EDIT", L"", ES_AUTOHSCROLL, 10, 48, 620, 24, h, ID_URL, WS_EX_CLIENTEDGE);
        int y = 82;
        mk(L"STATIC", L"IP vMix:", 0, 10, y + 3, 50, 18, h, 0);
        hHost = mk(L"EDIT", L"", ES_AUTOHSCROLL, 62, y, 110, 24, h, ID_HOST, WS_EX_CLIENTEDGE);
        mk(L"STATIC", L"Puerto:", 0, 182, y + 3, 45, 18, h, 0);
        hPort = mk(L"EDIT", L"", ES_NUMBER, 230, y, 55, 24, h, ID_PORT, WS_EX_CLIENTEDGE);
        mk(L"BUTTON", L"Detectar entradas", BS_PUSHBUTTON, 300, y - 2, 120, 28, h, ID_BTN_DETECT);
        mk(L"BUTTON", L"Leer web", BS_PUSHBUTTON, 428, y - 2, 95, 28, h, ID_BTN_LEER);
        hTema = mk(L"BUTTON", L"Modo oscuro", BS_PUSHBUTTON, 530, y - 2, 100, 28, h, ID_BTN_TEMA);
        hAuto = mk(L"BUTTON", L"Enviar a vMix al leer (y en directo, todo)", BS_AUTOCHECKBOX, 10, 114, 290, 22, h, ID_AUTO);
        hLive = mk(L"BUTTON", L"Si está en juego, actualizar cada 10 s", BS_AUTOCHECKBOX, 316, 114, 314, 22, h, ID_LIVE);

        // ---- pestanas
        const wchar_t* tn[5] = { L"INICIALIZAR DATOS", L"QUINTETOS", L"PARCIALES", L"RANKINGS", L"ESTADÍSTICAS" };
        const int tw[5] = { 150, 106, 106, 106, 140 };
        for (int i = 0, tx = 10; i < 5; tx += tw[i] + 3, i++) mk(L"BUTTON", tn[i], BS_OWNERDRAW, tx, 144, tw[i], 30, h, ID_TAB0 + i);

        const int py = 186;
        // ---- pestana 1: QUINTETOS
        mkp(0, L"STATIC", L"Entrada:", 0, 10, py + 3, 50, 18, h, 0);
        hInput = mkp(0, L"COMBOBOX", L"", CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL, 64, py, 566, 200, h, ID_INPUT);
        SendMessageW(hInput, CB_ADDSTRING, 0, (LPARAM)TODAS);
        mkp(0, L"STATIC", L"Lista local:", 0, 10, py + 37, 75, 18, h, 0);
        hFLoc = mkp(0, L"EDIT", L"", ES_AUTOHSCROLL, 90, py + 34, 200, 24, h, ID_FLOC, WS_EX_CLIENTEDGE);
        mkp(0, L"STATIC", L"Lista visit.:", 0, 310, py + 37, 75, 18, h, 0);
        hFVis = mkp(0, L"EDIT", L"", ES_AUTOHSCROLL, 390, py + 34, 240, 24, h, ID_FVIS, WS_EX_CLIENTEDGE);
        mkp(0, L"STATIC", L"Equipo local:", 0, 10, py + 67, 75, 18, h, 0);
        hFNLoc = mkp(0, L"EDIT", L"", ES_AUTOHSCROLL, 90, py + 64, 200, 24, h, ID_FNLOC, WS_EX_CLIENTEDGE);
        mkp(0, L"STATIC", L"Equipo visit.:", 0, 310, py + 67, 75, 18, h, 0);
        hFNVis = mkp(0, L"EDIT", L"", ES_AUTOHSCROLL, 390, py + 64, 240, 24, h, ID_FNVIS, WS_EX_CLIENTEDGE);
        mkp(0, L"STATIC", L"Nombre:", 0, 10, py + 105, 50, 18, h, 0);
        hFmt = mkp(0, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 64, py + 101, 190, 120, h, ID_FMT);
        SendMessageW(hFmt, CB_ADDSTRING, 0, (LPARAM)L"Solo apellido");
        SendMessageW(hFmt, CB_ADDSTRING, 0, (LPARAM)L"Nombre Apellido");
        SendMessageW(hFmt, CB_ADDSTRING, 0, (LPARAM)L"Apellido, Nombre (web)");
        mkp(0, L"BUTTON", L"Enviar quinteto", BS_PUSHBUTTON, 470, py + 98, 160, 32, h, ID_BTN_ENVIAR);
        mkp(0, L"STATIC", L"Vista previa:", 0, 10, py + 138, 200, 18, h, 0);
        hPrevQ = mkp(0, L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_VSCROLL, 10, py + 156, 620, 150, h, 0, WS_EX_CLIENTEDGE);

        // ---- pestana INICIALIZAR DATOS (la primera): nombres y escudos en todos los grafismos del proyecto
        mkp(4, L"STATIC", L"Lee los grafismos del proyecto de vMix y rellena en todos el nombre de cada equipo (campos EQUIPO LOC / EQUIPO VIS, NOMB EQUI..., o los que pongan EQUIPO LOCAL / EQUIPO VISITANTE) y, donde haya campos ESCUDO LOC / ESCUDO VIS (por ejemplo el MATCH ID), el escudo del equipo. También rellena pabellón, ciudad, número de jornada, fecha, hora, liga y temporada en los campos que se llamen así (p. ej. PABELLON-CIUDAD, NUMERO JORNADA). Usa la URL del partido.", 0, 10, py + 3, 620, 92, h, 0);
        mkp(4, L"BUTTON", L"Enviar datos del partido", BS_PUSHBUTTON, 400, py + 98, 230, 32, h, ID_BTN_INIT);
        mkp(4, L"STATIC", L"Grafismos actualizados:", 0, 10, py + 138, 200, 18, h, 0);
        hPrevI = mkp(4, L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_VSCROLL, 10, py + 156, 620, 150, h, 0, WS_EX_CLIENTEDGE);

        // ---- pestana PARCIALES (se abre justo despues de QUINTETOS)
        mkp(3, L"STATIC", L"Entrada:", 0, 10, py + 3, 50, 18, h, 0);
        hInputPc = mkp(3, L"COMBOBOX", L"", CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL, 64, py, 566, 200, h, ID_INPUTPC);
        SendMessageW(hInputPc, CB_ADDSTRING, 0, (LPARAM)TODAS);
        mkp(3, L"STATIC", L"Al acabar cada cuarto: elige el cuarto y pulsa el boton. Lee la web, guarda los puntos de ese cuarto y envia el grafismo con lo acumulado.", 0, 10, py + 36, 620, 36, h, 0);
        mkp(3, L"STATIC", L"Cuarto:", 0, 10, py + 80, 50, 18, h, 0);
        hCuarto = mkp(3, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 64, py + 76, 90, 120, h, ID_CUARTO);
        for (int i = 1; i <= 4; i++) { wchar_t q[8]; swprintf_s(q, L"%d", i); SendMessageW(hCuarto, CB_ADDSTRING, 0, (LPARAM)q); }
        SendMessageW(hCuarto, CB_SETCURSEL, 0, 0);
        mkp(3, L"BUTTON", L"Reiniciar", BS_PUSHBUTTON, 200, py + 98, 110, 32, h, ID_BTN_REINI);
        mkp(3, L"BUTTON", L"Enviar cuarto", BS_PUSHBUTTON, 450, py + 98, 180, 32, h, ID_BTN_CUARTO);
        mkp(3, L"STATIC", L"Parciales guardados:", 0, 10, py + 138, 200, 18, h, 0);
        hPrevP = mkp(3, L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_VSCROLL, 10, py + 156, 620, 150, h, 0, WS_EX_CLIENTEDGE);

        // ---- pestana 2: RANKINGS
        mkp(1, L"STATIC", L"Entrada:", 0, 10, py + 3, 50, 18, h, 0);
        hInputRk = mkp(1, L"COMBOBOX", L"", CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL, 64, py, 566, 200, h, ID_INPUTRK);
        SendMessageW(hInputRk, CB_ADDSTRING, 0, (LPARAM)TODAS);
        hFotos = mkp(1, L"BUTTON", L"Incluir la foto de cada jugador (se guardan en la carpeta \"fotos\")", BS_AUTOCHECKBOX, 10, py + 36, 560, 22, h, ID_FOTOS);
        mkp(1, L"STATIC", L"Muestra, por equipo, los 3 mejores en puntos, rebotes, asistencias y faltas (datos de la ficha del partido).", 0, 10, py + 66, 620, 36, h, 0);
        mkp(1, L"BUTTON", L"Enviar rankings", BS_PUSHBUTTON, 470, py + 98, 160, 32, h, ID_BTN_RANK);
        mkp(1, L"STATIC", L"Vista previa:", 0, 10, py + 138, 200, 18, h, 0);
        hPrevR = mkp(1, L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_VSCROLL, 10, py + 156, 620, 150, h, 0, WS_EX_CLIENTEDGE);

        // ---- pestana 3: ESTADISTICAS
        mkp(2, L"STATIC", L"Entrada:", 0, 10, py + 3, 50, 18, h, 0);
        hInputEst = mkp(2, L"COMBOBOX", L"", CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL, 64, py, 566, 200, h, ID_INPUTEST);
        SendMessageW(hInputEst, CB_ADDSTRING, 0, (LPARAM)TODAS);
        mkp(2, L"STATIC", L"Totales de cada equipo (tiros con porcentaje tal como los publica la ficha), marcador y parciales por cuarto.", 0, 10, py + 40, 620, 36, h, 0);
        mkp(2, L"BUTTON", L"Enviar estadísticas", BS_PUSHBUTTON, 450, py + 98, 180, 32, h, ID_BTN_ESTAD);
        mkp(2, L"STATIC", L"Vista previa:", 0, 10, py + 138, 200, 18, h, 0);
        hPrevE = mkp(2, L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_VSCROLL, 10, py + 156, 620, 150, h, 0, WS_EX_CLIENTEDGE);

        // ---- registro
        mk(L"STATIC", L"Registro:", 0, 10, 498, 200, 18, h, 0);
        hLog = mk(L"EDIT", L"", ES_MULTILINE | ES_READONLY | WS_VSCROLL, 10, 516, 620, 108, h, ID_LOG, WS_EX_CLIENTEDGE);
        cargarIni(); cargarCuartos(); actualizarPreviaP();
        SetTimer(h, 1, 10000, nullptr);
        SetTimer(h, 2, 30 * 60 * 1000, nullptr);   // busca actualizaciones cada 30 min
        SetTimer(h, 3, 4000, nullptr);             // borra restos de una actualizacion anterior (.old / .new)
        aplicarTema(h);
        buscarActualizacionAsync(h);
        return 0;
    }
    case WM_APP_NUEVAVER: {
        ws t = L"Nueva versión " + g_upVer;
        SetWindowTextW(hNueva, t.c_str()); EnableWindow(hNueva, TRUE); ShowWindow(hNueva, SW_SHOW);
        static ws avisada;
        if (avisada != g_upVer) { avisada = g_upVer; log(L"Hay una nueva versión disponible (" + g_upVer + L"). Pulsa el botón \"Nueva versión\" para instalarla."); }
        return 0;
    }
    case WM_APP_ACTLISTA:
        if (w) {
            log(L"Instalando la versión " + g_upVer + L" y reiniciando...");
            guardarIni();
            if (instalarYReiniciar()) { DestroyWindow(h); return 0; }   // sin limpieza de cierre: la URL y los parciales del partido se conservan
        }
        log(L"ERROR al actualizar: " + g_upErr);
        SetWindowTextW(hNueva, (L"Nueva versión " + g_upVer).c_str()); EnableWindow(hNueva, TRUE);
        MessageBoxW(h, (L"No se pudo actualizar: " + g_upErr).c_str(), L"DATOS FEB", MB_OK | MB_ICONWARNING);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(w)) {
        case ID_ACERCA: acercaDe(h); return 0;
        case ID_LINKFEB: case ID_BTN_IRWEB: {   // abre los resultados del año elegido: .../primerafeb/1/<año>
            wchar_t a[8] = {}; GetWindowTextW(hAnyo, a, 8);
            ShellExecuteW(h, L"open", (ws(FEB_RESULTADOS) + a).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return 0;
        }
        case ID_BTN_NUEVA:
            if (g_upVer.empty()) return 0;
            EnableWindow(hNueva, FALSE); SetWindowTextW(hNueva, L"Instalando...");
            PostMessageW(h, WM_APP_ACTLISTA, 1, 0);   // la nueva version ya esta descargada (.new)
            return 0;
        case ID_TAB0: case ID_TAB1: case ID_TAB2: case ID_TAB3: case ID_TAB4:
            selTab(PAGINA[LOWORD(w) - ID_TAB0]);
            return 0;
        case ID_BTN_LEER:
            leerWeb();
            if (g_tiene && SendMessageW(hAuto, BM_GETCHECK, 0, 0) == BST_CHECKED) enviarPestanaActiva(false);
            return 0;
        case ID_BTN_ESTAD: guardarIni(); if (leerWeb()) enviarEstadisticas(); return 0;   // los botones de envio leen la web en ese momento
        case ID_BTN_CUARTO: guardarIni(); guardarCuarto(); return 0;
        case ID_BTN_INIT: guardarIni(); inicializarDatos(); return 0;
        case ID_BTN_REINI:
            if (MessageBoxW(h, L"Borrar los parciales guardados de todos los cuartos?", L"DATOS FEB", MB_YESNO | MB_ICONQUESTION) == IDYES) {
                for (int i = 0; i < 4; i++) g_qL[i].clear(), g_qV[i].clear();
                guardarCuartos(); actualizarPreviaP(); SendMessageW(hCuarto, CB_SETCURSEL, 0, 0); log(L"Parciales reiniciados."); guardarIni(); enviarParciales();   // el grafismo se vacia tambien
            }
            return 0;
        case ID_BTN_RANK:  guardarIni(); if (leerWeb()) enviarRankings(); return 0;
        case ID_BTN_ENVIAR: guardarIni(); if (leerWeb()) enviarQuintetos(); return 0;
        case ID_BTN_TEMA:
            g_dark = !g_dark;
            aplicarTema(h);
            guardarIni();
            return 0;
        case ID_BTN_DETECT:
            detectarEntradas();
            return 0;
        case ID_FMT:
            if (HIWORD(w) == CBN_SELCHANGE) actualizarPrevia();
            return 0;
        }
        break;
    case WM_CLOSE: {   // cierre con barra de limpieza: no debe quedar nada del partido para el siguiente
        guardarIni();
        ShowWindow(h, SW_HIDE);
        HINSTANCE hi = GetModuleHandleW(nullptr);
        Splash sp = splashCrear(hi);
        auto paso = [&](int pct, const wchar_t* txt) { splashPaso(sp, pct, txt); Sleep(350); };
        paso(5, L"Cerrando: limpieza de datos del partido...");
        { // fotos de jugadores y escudos (junto al exe y, si hizo falta, en ProgramData)
            int n = borrarContenido(exeDir() + L"fotos\\") + borrarContenido(dirComun() + L"fotos\\");
            borrarContenido(exeDir() + L"escudos\\"); borrarContenido(dirComun() + L"escudos\\");
            paso(35, (L"Fotos y escudos borrados (" + std::to_wstring(n) + L" fotos)").c_str());
        }
        for (int i = 0; i < 4; i++) g_qL[i].clear(), g_qV[i].clear();
        WritePrivateProfileStringW(L"parciales", nullptr, nullptr, iniPath().c_str());
        paso(60, L"Parciales por cuarto borrados");
        DeleteFileW((exeDir() + L"datosfeb_cli.txt").c_str());
        g_partido = Partido(); g_tiene = false;
        g_saliendo = true;   // WM_DESTROY ya no vuelve a guardar la configuracion
        SetWindowTextW(hUrl, L"");
        DeleteFileW(iniPath().c_str());   // configuracion completa: URL, IP/puerto de vMix, entradas, nombres de campos, tema...
        DeleteFileW((exeDir() + L"quintetos.ini").c_str());   // (y la antigua, que si no se migraria de nuevo)
        paso(85, L"URL, configuración y datos del partido borrados");
        paso(100, L"Limpieza completada");
        Sleep(300);
        splashCerrar(sp);
        DestroyWindow(h);
        return 0;
    }
    case WM_TIMER:   // partido en juego: relee la web cada 10 s (y reenvia si "Enviar a vMix al leer" esta activo)
        if (w == 2) { buscarActualizacionAsync(h); return 0; }
        if (w == 3) {   // limpieza tras actualizar: el exe anterior ya se ha cerrado
            ws e = exePath();   // (el .new es la descarga pendiente: no se toca)
            DeleteFileW((e + L".old").c_str());
            if (GetFileAttributesW((e + L".old").c_str()) == INVALID_FILE_ATTRIBUTES) KillTimer(h, 3);
            return 0;
        }
        if (w == 1) {
            static bool ocupado = false;
            if (ocupado || !g_tiene || !g_partido.enVivo) return 0;   // todas las pestanas se actualizan
            if (SendMessageW(hLive, BM_GETCHECK, 0, 0) != BST_CHECKED) return 0;
            ocupado = true; g_silenciar = true;
            if (SendMessageW(hAuto, BM_GETCHECK, 0, 0) == BST_CHECKED) {
                // en directo se refrescan todos los grafismos que cambian durante el partido, este o no abierta su pestana
                if (leerWeb(true)) {
                    enviarEstadisticas(); enviarRankings(); enviarParciales();
                    if (g_tab == 0) enviarQuintetos(); else if (g_tab == 4) inicializarDatos();
                }
            } else leerWeb(true);
            g_silenciar = false; ocupado = false;
        }
        return 0;
    case WM_DESTROY:
        KillTimer(h, 1);
        guardarIni();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int show) {
    INITCOMMONCONTROLSEX ic = { sizeof(ic), ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&ic);
    {   // modo prueba sin ventana: datosfeb.exe --cli <url> <host> <puerto> <input>  -> salida en datosfeb_cli.txt
        int argc = 0; LPWSTR* av = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (argc >= 3 && ws(av[1]) == L"--stats") {   // datosfeb.exe --stats <url>  -> vuelca las estadisticas a datosfeb_cli.txt
            FILE* f = nullptr; _wfopen_s(&f, L"datosfeb_cli.txt", L"wb");
            s8 html; ws err; Partido p;
            if (!descargar(av[2], html, err) || !parsear(html, p, err)) { s8 u = toUtf8(L"ERROR " + err); fwrite(u.data(), 1, u.size(), f); fclose(f); return 1; }
            if (p.local.jugadores.empty()) { ws e2; if (!rellenarDesdeApi(html, av[2], p, e2)) { s8 u = toUtf8(L"API: " + e2 + L"\r\n"); fwrite(u.data(), 1, u.size(), f); } }
            auto vol = [&](const Equipo& e) {
                const Stats& s = e.est;
                ws t = e.nombre + L" logo=" + e.logoId + L" quinteto=" + std::to_wstring(e.quinteto.size()) + L" jug=" + std::to_wstring(e.jugadores.size()) + L" marcador=" + e.marcador + L" parciales=";
                for (auto& q : e.parciales) t += q + L",";
                t += L"\r\n  pts=" + s.pts + L" tc=" + s.tc + L" t2=" + s.t2 + L" t3=" + s.t3 + L" tl=" + s.tl + L" reb=" + s.reb + L" ast=" + s.ast +
                     L" rob=" + s.rob + L" per=" + s.per + L" tap=" + s.tap + L" fal=" + s.fal + L" val=" + s.val + L"\r\n";
                s8 u = toUtf8(t); fwrite(u.data(), 1, u.size(), f);
            };
            vol(p.local); vol(p.visitante);
            { p.jornada = buscarJornada(html, av[2], p); ws t = L"pabellon=" + p.pabellon + L" ciudad=" + p.ciudad + L" liga=" + p.liga + L" temp=" + p.temporada + L" fecha=" + p.fecha + L" hora=" + p.hora + L" jornada=" + p.jornada + L" dbg=" + g_dbg + L"\r\n"; s8 u = toUtf8(t); fwrite(u.data(), 1, u.size(), f); }
            fclose(f); return 0;
        }
        if (argc >= 2 && ws(av[1]) == L"--update-check") {   // datosfeb.exe --update-check -> escribe en datosfeb_cli.txt la ultima version publicada en Drive
            FILE* f = nullptr; _wfopen_s(&f, L"datosfeb_cli.txt", L"wb");
            ws v, id, e; bool ok = buscarArchivo(id, e) && descargarYValidar(id, v, e);
            DeleteFileW((exePath() + L".new").c_str());
            s8 u = toUtf8(ws(L"ok=") + (ok ? L"1" : L"0") + L" version=" + v + L" id=" + id + L" err=" + e + L" actual=" + APP_VER_WSTR + L"\r\n");
            fwrite(u.data(), 1, u.size(), f); fclose(f); return 0;
        }
        if (argc >= 3 && ws(av[1]) == L"--rank") {   // datosfeb.exe --rank <url>  -> vuelca rankings y descarga las fotos
            ULONG_PTR tok = 0; { Gdiplus::GdiplusStartupInput gi; Gdiplus::GdiplusStartup(&tok, &gi, nullptr); }
            FILE* f = nullptr; _wfopen_s(&f, L"datosfeb_cli.txt", L"wb");
            auto out = [&](const ws& s) { s8 u = toUtf8(s + L"\r\n"); fwrite(u.data(), 1, u.size(), f); };
            s8 html; ws err; Partido p;
            if (!descargar(av[2], html, err) || !parsear(html, p, err)) { out(L"ERROR " + err); fclose(f); return 1; }
            for (int t = 0; t < 2; t++) {
                const Equipo& q = t ? p.visitante : p.local;
                out(q.nombre + L" (" + std::to_wstring(q.jugadores.size()) + L" jugadores)");
                for (int c = 0; c < 4; c++) {
                    ws l = ws(L"  ") + RK_CAT[c] + L": ";
                    for (auto& r : top3(q, c)) l += r.nombre + L" [" + r.valor + L"] id=" + r.id + L" -> " + fotoLocal(r.id) + L" ; ";
                    out(l);
                }
            }
            fclose(f); return 0;
        }
        if (argc >= 6 && ws(av[1]) == L"--cli") {
            FILE* f = nullptr; _wfopen_s(&f, L"datosfeb_cli.txt", L"wb");
            auto out = [&](const ws& s) { s8 u = toUtf8(s + L"\r\n"); fwrite(u.data(), 1, u.size(), f); };
            s8 html; ws err; Partido p;
            if (!descargar(av[2], html, err) || !parsear(html, p, err)) { out(L"ERROR " + err); fclose(f); return 1; }
            if (p.local.jugadores.empty()) { ws e2; rellenarDesdeApi(html, av[2], p, e2); }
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
    ULONG_PTR gdipTok = 0; { Gdiplus::GdiplusStartupInput gi; Gdiplus::GdiplusStartup(&gdipTok, &gi, nullptr); }
    INITCOMMONCONTROLSEX ic2 = { sizeof(ic2), ICC_PROGRESS_CLASS };
    InitCommonControlsEx(&ic2);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc; wc.hInstance = hi;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"DatosFEB";
    RegisterClassW(&wc);

    // ---- splash con barra de carga; cada paso hace una inicializacion real
    int nFuentes = asegurarFuentes();   // antes del splash, para que ya use la tipografia de la serie
    Splash sp = splashCrear(hi);
    HWND w = nullptr;
    auto paso = [&](int pct, const wchar_t* txt) { splashPaso(sp, pct, txt); Sleep(260); };
    paso(5,  L"Iniciando componentes...");
    if (nFuentes) paso(15, (L"Tipografía Ciutadella instalada (" + std::to_wstring(nFuentes) + L" estilos)").c_str());
    else if (!g_msgFuentes.empty()) paso(15, L"AVISO: falta Ciutadella y la carpeta \"fuentes\"");
    paso(25, L"Cargando configuración...");
    GetPrivateProfileIntW(L"cfg", L"auto", 0, iniPath().c_str());
    paso(45, L"Inicializando red (Winsock)...");
    { WSADATA wd; WSAStartup(MAKEWORD(2, 2), &wd); }
    paso(65, L"Preparando lector web (WinHTTP)...");
    { HINTERNET s0 = WinHttpOpen(L"DatosFEB", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0); if (s0) WinHttpCloseHandle(s0); }
    paso(85, L"Creando interfaz...");
    RECT r = { 0, 0, 640, 634 };
    AdjustWindowRect(&r, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, TRUE);   // con barra de menu
    HMENU menu = CreateMenu(); AppendMenuW(menu, MF_STRING, ID_ACERCA, L"Acerca de");
    ws titulo = ws(APP_NAME_WSTR) + L"  v" + APP_VER_WSTR;
    w = CreateWindowW(L"DatosFEB", titulo.c_str(),
                      WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                      CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                      nullptr, menu, hi, nullptr);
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
