#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <mmsystem.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <shlwapi.h>
#include <cstdarg>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <random>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "pulse_dsp.h"

using pulse::Vec;
using pulse::Params;
using pulse::Result;

#define ID_LOAD      1001
#define ID_RECORD    1002
#define ID_DEFAULTS  1003
#define ID_RUN       1004
#define ID_RUNALL    1005
#define ID_PLAYO     1006
#define ID_PLAYR     1007
#define ID_SAVE      1008
#define ID_SWEEP     1009
#define ID_NOISE     1010
#define ID_EDIT      1100

#define WM_REC_DONE    (WM_APP + 1)
#define WM_SWEEP_DONE  (WM_APP + 2)

static const int FS = 8000;
static const int PANEL_HEAD = 44;
static const int TECH_COUNT = 5;
static const int TAB_COUNT = 7;
static const wchar_t* TECH_NAMES[TECH_COUNT] = {L"PAM", L"PWM", L"PPM", L"PCM", L"DM"};
static const int SWEEP_SNR[8] = {0, 3, 6, 9, 12, 15, 20, 30};
static const int SWEEP_COUNT = 8;

static const COLORREF C_BG = RGB(23, 23, 26);
static const COLORREF C_PANEL = RGB(32, 32, 37);
static const COLORREF C_INSET = RGB(26, 26, 30);
static const COLORREF C_BORDER = RGB(58, 58, 68);
static const COLORREF C_TEXT = RGB(234, 234, 238);
static const COLORREF C_DIM = RGB(146, 146, 158);
static const COLORREF C_PLOTBG = RGB(18, 18, 21);
static const COLORREF C_GRID = RGB(50, 50, 58);
static const COLORREF C_AXIS = RGB(96, 96, 108);
static const COLORREF C_BTN = RGB(41, 41, 48);
static const COLORREF C_BTN_DOWN = RGB(30, 30, 36);
static const COLORREF C_ACCENT = RGB(74, 158, 255);

static const COLORREF TECH_COL[5] = {RGB(58, 152, 222), RGB(232, 112, 62), RGB(240, 192, 72),
                                     RGB(176, 96, 196), RGB(142, 196, 74)};
static const COLORREF COL_BLUE = RGB(58, 152, 222);
static const COLORREF COL_ORANGE = RGB(232, 112, 62);

enum { TAB_SIGNAL = 0, TAB_COMPARE = 6 };

struct Series {
    Vec x;
    Vec y;
    COLORREF color;
    std::wstring name;
    bool line;
    bool marker;
    bool stem;
    int width;
    Series() : color(RGB(255, 255, 255)), line(true), marker(false), stem(false), width(2) {}
};

struct Plot {
    std::wstring title;
    std::wstring xlab;
    std::wstring ylab;
    std::vector<Series> series;
    std::wstring emptyMsg;
    bool fixX;
    double x0f;
    double x1f;
    bool logY;
    bool showX;
    bool showY;
    int legendPos;
    RECT rc;
    Plot() : fixX(false), x0f(0), x1f(1), logY(false), showX(true), showY(true), legendPos(0) {}
};

static const int F_NB = 0;
static const int F_SNR = 1;
static const int F_L = 2;
static const int F_R = 3;
static const int F_W0 = 4;
static const int F_W1 = 5;
static const int F_PW = 6;
static const int F_P0 = 7;
static const int F_P1 = 8;
static const int F_DELTA = 9;

struct App {
    HINSTANCE inst;
    HWND hwnd;
    HFONT fUI;
    HFONT fSmall;
    HFONT fBold;
    HFONT fTick;
    HFONT fHdr;
    HBRUSH brEdit;
    HBRUSH brBg;

    Vec raw;
    int rawRate;
    Vec m;
    double scale;
    std::wstring fileText;
    Result res[TECH_COUNT];
    bool has[TECH_COUNT];
    int resL[TECH_COUNT];
    Params p;
    int tab;
    int rowH;
    int hdrH;
    int grpGap;
    int audioH;
    int scrollY;
    int scrollMax;

    HWND lblFile;
    HWND btnLoad;
    HWND btnRecord;
    HWND btnDefaults;
    HWND btnRun;
    HWND btnRunAll;
    HWND btnPlayO;
    HWND btnPlayR;
    HWND btnSave;
    HWND btnSweep;
    HWND edit[10];

    RECT rcAudio;
    RECT rcParams;
    RECT rcTabs;
    RECT rcPanel;
    RECT tabRect[TAB_COUNT];
    RECT rcEdit[10];
    RECT rcNoise;
    RECT rcFile;
    RECT rcTx;
    RECT rcRx;
    RECT rcRecon;
    RECT rcMsLabel;
    RECT rcButtons;
    RECT rcOrig;
    RECT rcZoom;
    RECT rcTable;
    RECT rcMse;
    RECT rcSnr;
    RECT rcBer;
    RECT rcTheory;
    RECT rcParamView;

    std::thread playThread;
    std::atomic<bool> playStop;
    std::thread recThread;
    std::atomic<bool> recStop;
    bool noiseOn;
    int boxH;
    bool recording;
    bool recFailed;
    std::vector<short> recData;
    int recRate;
    std::thread sweepThread;
    bool sweeping;
    bool sweepDone;
    std::vector<double> sweepX;
    std::vector<double> sweepMse[5];
    std::vector<double> sweepSnr[5];
    std::vector<double> sweepBer[2];

    App()
        : inst(0), hwnd(0), fUI(0), fSmall(0), fBold(0), fTick(0), fHdr(0), brEdit(0), brBg(0),
          rawRate(0), scale(1.0), tab(0), rowH(30), hdrH(26), grpGap(8), audioH(136), scrollY(0),
          scrollMax(0), lblFile(0), btnLoad(0), btnRecord(0), btnDefaults(0), btnRun(0),
          btnRunAll(0), btnPlayO(0), btnPlayR(0), btnSave(0), btnSweep(0),
          playStop(false), recStop(false), noiseOn(true), boxH(32), recording(false), recFailed(false), recRate(0),
          sweeping(false), sweepDone(false) {
        for (int k = 0; k < TECH_COUNT; ++k) {
            has[k] = false;
            resL[k] = 64;
        }
        for (int k = 0; k < 10; ++k) {
            edit[k] = 0;
            SetRectEmpty(&rcEdit[k]);
        }
        SetRectEmpty(&rcNoise);
    }
};

static App app;

static void fail(const std::wstring& msg) {
    MessageBoxW(app.hwnd, msg.c_str(), L"Error", MB_OK | MB_ICONWARNING);
}

static std::wstring fmt(const wchar_t* f, ...) {
    wchar_t buf[512];
    va_list ap;
    va_start(ap, f);
    _vsnwprintf(buf, 511, f, ap);
    va_end(ap);
    buf[511] = 0;
    return std::wstring(buf);
}

static int CALLBACK enum_font_proc(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM lp) {
    *(bool*)lp = true;
    return 0;
}

static bool font_exists(const wchar_t* name) {
    bool found = false;
    LOGFONTW lf;
    ZeroMemory(&lf, sizeof(lf));
    lf.lfCharSet = DEFAULT_CHARSET;
    wcsncpy(lf.lfFaceName, name, LF_FACESIZE - 1);
    HDC dc = GetDC(0);
    EnumFontFamiliesExW(dc, &lf, enum_font_proc, (LPARAM)&found, 0);
    ReleaseDC(0, dc);
    return found;
}

static const wchar_t* pick_face() {
    if (font_exists(L"Segoe UI")) return L"Segoe UI";
    if (font_exists(L"Bahnschrift")) return L"Bahnschrift";
    if (font_exists(L"Tahoma")) return L"Tahoma";
    return L"Segoe UI";
}

static HFONT make_font(int pt, bool bold) {
    LOGFONTW lf;
    ZeroMemory(&lf, sizeof(lf));
    lf.lfHeight = -MulDiv(pt, 96, 72);
    lf.lfWeight = bold ? FW_SEMIBOLD : FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    lf.lfPitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
    wcsncpy(lf.lfFaceName, pick_face(), LF_FACESIZE - 1);
    return CreateFontIndirectW(&lf);
}

static void fill_rect(HDC dc, const RECT& r, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &r, b);
    DeleteObject(b);
}

static void frame_rect(HDC dc, const RECT& r, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c);
    FrameRect(dc, &r, b);
    DeleteObject(b);
}

static void round_panel(HDC dc, const RECT& r, COLORREF fill, COLORREF border, int radius) {
    HBRUSH b = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ ob = SelectObject(dc, b);
    HGDIOBJ op = SelectObject(dc, pen);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(b);
    DeleteObject(pen);
}

static void draw_text(HDC dc, const std::wstring& s, RECT r, UINT fmtFlags, HFONT f, COLORREF c) {
    HGDIOBJ oldF = SelectObject(dc, f);
    int oldMode = SetBkMode(dc, TRANSPARENT);
    COLORREF oldC = SetTextColor(dc, c);
    DrawTextW(dc, s.c_str(), (int)s.size(), &r, fmtFlags);
    SetTextColor(dc, oldC);
    SetBkMode(dc, oldMode);
    SelectObject(dc, oldF);
}

static std::wstring ber_text(double b) {
    if (b < 0) return L"NaN";
    return fmt(L"%.2e", b);
}

static std::wstring rate_text(double r) {
    if (r < 0) return L"NaN";
    return fmt(L"%.1f", r);
}
static bool read_wav(const std::wstring& path, Vec& out, int& rate) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart < 44 || sz.QuadPart > 200000000LL) {
        CloseHandle(h);
        return false;
    }
    std::vector<unsigned char> buf((size_t)sz.QuadPart);
    DWORD got = 0;
    BOOL ok = ReadFile(h, buf.data(), (DWORD)buf.size(), &got, 0);
    CloseHandle(h);
    if (!ok || got < 44) return false;
    if (memcmp(buf.data(), "RIFF", 4) != 0 || memcmp(buf.data() + 8, "WAVE", 4) != 0) return false;

    int fmtTag = 0, channels = 0, bits = 0;
    int sampleRate = 0;
    const unsigned char* data = 0;
    size_t dataLen = 0;
    size_t pos = 12;
    while (pos + 8 <= buf.size()) {
        const unsigned char* ck = buf.data() + pos;
        DWORD len = (DWORD)ck[4] | ((DWORD)ck[5] << 8) | ((DWORD)ck[6] << 16) | ((DWORD)ck[7] << 24);
        if (memcmp(ck, "fmt ", 4) == 0 && len >= 16 && pos + 8 + len <= buf.size()) {
            const unsigned char* f = ck + 8;
            fmtTag = f[0] | (f[1] << 8);
            channels = f[2] | (f[3] << 8);
            sampleRate = (int)((DWORD)f[4] | ((DWORD)f[5] << 8) | ((DWORD)f[6] << 16) | ((DWORD)f[7] << 24));
            bits = f[14] | (f[15] << 8);
            if (fmtTag == 0xFFFE && len >= 40) {
                fmtTag = f[24] | (f[25] << 8);
            }
        } else if (memcmp(ck, "data", 4) == 0) {
            data = ck + 8;
            dataLen = len;
            if (pos + 8 + len > buf.size()) dataLen = buf.size() - pos - 8;
            break;
        }
        pos += 8 + len + (len & 1);
    }
    if (!data || channels < 1 || sampleRate <= 0) return false;
    if (fmtTag != 1 && fmtTag != 3) return false;
    if (bits != 8 && bits != 16 && bits != 24 && bits != 32 && bits != 64) return false;
    if (fmtTag == 3 && bits != 32 && bits != 64) return false;

    int bytesPer = bits / 8;
    size_t frames = dataLen / (size_t)(bytesPer * channels);
    if (frames < 1) return false;
    out.assign(frames, 0.0);
    for (size_t i = 0; i < frames; ++i) {
        double acc = 0;
        for (int c = 0; c < channels; ++c) {
            const unsigned char* s = data + (i * channels + c) * bytesPer;
            double v = 0;
            if (fmtTag == 3) {
                if (bits == 32) {
                    float fv;
                    memcpy(&fv, s, 4);
                    v = fv;
                } else {
                    double dv;
                    memcpy(&dv, s, 8);
                    v = dv;
                }
            } else if (bits == 8) {
                v = ((int)s[0] - 128) / 128.0;
            } else if (bits == 16) {
                short sv = (short)(s[0] | (s[1] << 8));
                v = sv / 32768.0;
            } else if (bits == 24) {
                int iv = s[0] | (s[1] << 8) | (s[2] << 16);
                if (iv & 0x800000) iv |= ~0xFFFFFF;
                v = iv / 8388608.0;
            } else {
                int iv;
                memcpy(&iv, s, 4);
                v = iv / 2147483648.0;
            }
            acc += v;
        }
        out[i] = acc / channels;
    }
    rate = sampleRate;
    return true;
}

static bool decode_media(const std::wstring& path, Vec& out, int& rate) {
    IMFSourceReader* reader = 0;
    HRESULT hr = MFCreateSourceReaderFromURL(path.c_str(), 0, &reader);
    if (FAILED(hr) || !reader) return false;

    IMFMediaType* mt = 0;
    MFCreateMediaType(&mt);
    mt->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    mt->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    hr = reader->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, mt);
    mt->Release();
    if (FAILED(hr)) {
        reader->Release();
        return false;
    }

    IMFMediaType* outType = 0;
    hr = reader->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, &outType);
    if (FAILED(hr)) {
        reader->Release();
        return false;
    }
    WAVEFORMATEX* wfx = 0;
    UINT32 wfxSize = 0;
    hr = MFCreateWaveFormatExFromMFMediaType(outType, &wfx, &wfxSize);
    outType->Release();
    if (FAILED(hr) || !wfx) {
        reader->Release();
        return false;
    }

    int channels = wfx->nChannels;
    int bits = wfx->wBitsPerSample;
    rate = wfx->nSamplesPerSec;
    if (channels < 1 || bits != 16) {
        CoTaskMemFree(wfx);
        reader->Release();
        return false;
    }

    out.clear();
    for (;;) {
        DWORD flags = 0;
        IMFSample* sample = 0;
        hr = reader->ReadSample((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, 0, &flags, 0, &sample);
        if (FAILED(hr)) break;
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
            if (sample) sample->Release();
            break;
        }
        if (sample) {
            IMFMediaBuffer* buf = 0;
            if (SUCCEEDED(sample->ConvertToContiguousBuffer(&buf)) && buf) {
                BYTE* ptr = 0;
                DWORD len = 0;
                if (SUCCEEDED(buf->Lock(&ptr, 0, &len)) && ptr) {
                    const short* s = (const short*)ptr;
                    size_t frames = len / (2 * (size_t)channels);
                    size_t base = out.size();
                    out.resize(base + frames);
                    for (size_t i = 0; i < frames; ++i) {
                        double acc = 0;
                        for (int c = 0; c < channels; ++c) acc += s[i * channels + c];
                        out[base + i] = acc / channels / 32768.0;
                    }
                    buf->Unlock();
                }
                buf->Release();
            }
            sample->Release();
        }
        if (out.size() > 80000000u) break;
    }
    CoTaskMemFree(wfx);
    reader->Release();
    return !out.empty();
}
static void play_thread_proc(std::vector<short> data) {
    WAVEFORMATEX wf;
    ZeroMemory(&wf, sizeof(wf));
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 1;
    wf.nSamplesPerSec = FS;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 2;
    wf.nAvgBytesPerSec = FS * 2;

    HWAVEOUT hwo = 0;
    if (waveOutOpen(&hwo, WAVE_MAPPER, &wf, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) return;

    WAVEHDR hdr;
    ZeroMemory(&hdr, sizeof(hdr));
    hdr.lpData = (LPSTR)data.data();
    hdr.dwBufferLength = (DWORD)(data.size() * sizeof(short));
    waveOutPrepareHeader(hwo, &hdr, sizeof(hdr));
    waveOutWrite(hwo, &hdr, sizeof(hdr));

    while (!app.playStop.load()) {
        if (hdr.dwFlags & WHDR_DONE) break;
        Sleep(20);
    }
    waveOutReset(hwo);
    waveOutUnprepareHeader(hwo, &hdr, sizeof(hdr));
    waveOutClose(hwo);
}

static void stop_playback() {
    app.playStop = true;
    if (app.playThread.joinable()) app.playThread.join();
}

static void play_samples(const Vec& v) {
    if (v.empty()) return;
    stop_playback();
    std::vector<short> data(v.size());
    for (size_t i = 0; i < v.size(); ++i) {
        double s = v[i] * 32767.0;
        if (s > 32767) s = 32767;
        if (s < -32768) s = -32768;
        data[i] = (short)lround(s);
    }
    app.playStop = false;
    app.playThread = std::thread(play_thread_proc, data);
}

static void record_thread_proc(int sampleRate) {
    WAVEFORMATEX wf;
    ZeroMemory(&wf, sizeof(wf));
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 1;
    wf.nSamplesPerSec = sampleRate;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 2;
    wf.nAvgBytesPerSec = sampleRate * 2;

    HWAVEIN hwi = 0;
    if (waveInOpen(&hwi, WAVE_MAPPER, &wf, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        app.recFailed = true;
        app.recData.clear();
        PostMessageW(app.hwnd, WM_REC_DONE, 0, 0);
        return;
    }

    const int BUF_COUNT = 8;
    const int BUF_SAMPLES = sampleRate / 10;
    std::vector<std::vector<short>> bufs(BUF_COUNT);
    std::vector<WAVEHDR> hdrs(BUF_COUNT);
    for (int i = 0; i < BUF_COUNT; ++i) {
        bufs[i].assign(BUF_SAMPLES, 0);
        ZeroMemory(&hdrs[i], sizeof(WAVEHDR));
        hdrs[i].lpData = (LPSTR)bufs[i].data();
        hdrs[i].dwBufferLength = (DWORD)(BUF_SAMPLES * sizeof(short));
        waveInPrepareHeader(hwi, &hdrs[i], sizeof(WAVEHDR));
        waveInAddBuffer(hwi, &hdrs[i], sizeof(WAVEHDR));
    }
    waveInStart(hwi);

    size_t limit = (size_t)sampleRate * 10;
    app.recData.clear();
    app.recData.reserve(limit);
    DWORD idle = 0;
    while (!app.recStop.load()) {
        bool any = false;
        for (int i = 0; i < BUF_COUNT; ++i) {
            if (hdrs[i].dwFlags & WHDR_DONE) {
                size_t got = hdrs[i].dwBytesRecorded / sizeof(short);
                if (got > 0) {
                    app.recData.insert(app.recData.end(), bufs[i].begin(), bufs[i].begin() + (long)got);
                }
                any = true;
                hdrs[i].dwFlags &= ~WHDR_DONE;
                hdrs[i].dwBytesRecorded = 0;
                if (!app.recStop.load() && app.recData.size() < limit) {
                    waveInAddBuffer(hwi, &hdrs[i], sizeof(WAVEHDR));
                }
            }
        }
        if (app.recData.size() >= limit) break;
        if (!any) {
            Sleep(15);
            if (++idle > 400) break;
        } else {
            idle = 0;
        }
    }
    waveInStop(hwi);
    waveInReset(hwi);
    for (int i = 0; i < BUF_COUNT; ++i) waveInUnprepareHeader(hwi, &hdrs[i], sizeof(WAVEHDR));
    waveInClose(hwi);
    PostMessageW(app.hwnd, WM_REC_DONE, 0, 0);
}

static void clear_results() {
    for (int k = 0; k < TECH_COUNT; ++k) {
        app.res[k] = Result();
        app.has[k] = false;
    }
    app.sweepDone = false;
    for (int k = 0; k < 5; ++k) {
        app.sweepMse[k].clear();
        app.sweepSnr[k].clear();
    }
    app.sweepBer[0].clear();
    app.sweepBer[1].clear();
    app.sweepX.clear();
}

static bool prepare_signal(const Vec& in, int fs0, bool fromMic, const std::wstring& name) {
    Vec out;
    double sc = 0;
    int rc = pulse::prepare_signal(in, fs0, out, sc);
    if (rc == pulse::PREP_EMPTY) {
        fail(L"The file has no audio in it.");
        return false;
    }
    if (rc == pulse::PREP_SHORT) {
        if (fromMic) fail(L"The recording is too short. Record 5 seconds or more.");
        else fail(L"The recording is too short. Use 5 seconds or more.");
        return false;
    }
    if (rc == pulse::PREP_SILENT) {
        fail(L"The recording is silent.");
        return false;
    }
    clear_results();
    stop_playback();
    app.raw = in;
    app.rawRate = fs0;
    app.m = out;
    app.scale = sc;
    double secs = (double)in.size() / fs0;
    if (fromMic) app.fileText = fmt(L"Microphone  %.1f s", secs);
    else app.fileText = fmt(L"%s  %.1f s  %d Hz", name.c_str(), secs, fs0);
    SetWindowTextW(app.lblFile, app.fileText.c_str());
    return true;
}
static double nice_step(double range, int want) {
    if (!(range > 0) || want < 1) return 1;
    double raw = range / want;
    double e = std::pow(10.0, std::floor(std::log10(raw)));
    double f = raw / e;
    double m = (f <= 1.0) ? 1.0 : (f <= 2.0) ? 2.0 : (f <= 5.0) ? 5.0 : 10.0;
    return m * e;
}

static std::wstring tick_text(double v, double step) {
    double a = std::fabs(v);
    if (a < 1e-12) return L"0";
    int digits = 0;
    if (step < 1) digits = (int)std::ceil(-std::log10(step) + 0.001);
    if (digits > 4) digits = 4;
    if (a >= 100000 || (a < 0.001 && a > 0)) return fmt(L"%.0e", v);
    std::wstring s = fmt(L"%.*f", digits, v);
    if (s == L"-0") s = L"0";
    return s;
}

static void draw_pow10(HDC dc, int xRight, int yMid, int exp) {
    std::wstring base = L"10";
    std::wstring es = fmt(L"%d", exp);
    SIZE s1, s2;
    HGDIOBJ of = SelectObject(dc, app.fTick);
    GetTextExtentPoint32W(dc, base.c_str(), 2, &s1);
    SelectObject(dc, app.fSmall);
    GetTextExtentPoint32W(dc, es.c_str(), (int)es.size(), &s2);
    SelectObject(dc, of);
    int x0 = xRight - (s1.cx + s2.cx);
    int oldMode = SetBkMode(dc, TRANSPARENT);
    COLORREF oldC = SetTextColor(dc, RGB(200, 200, 208));
    SelectObject(dc, app.fTick);
    TextOutW(dc, x0, yMid - s1.cy / 2, base.c_str(), 2);
    SelectObject(dc, app.fSmall);
    TextOutW(dc, x0 + s1.cx - 1, yMid - s1.cy / 2 - 5, es.c_str(), (int)es.size());
    SetTextColor(dc, oldC);
    SetBkMode(dc, oldMode);
    SelectObject(dc, of);
}

static void draw_plot(HDC dc, const Plot& pl) {
    RECT r = pl.rc;
    if (r.right - r.left < 90 || r.bottom - r.top < 60) return;
    fill_rect(dc, r, C_PLOTBG);

    if (pl.series.empty() && !pl.emptyMsg.empty()) {
        draw_text(dc, pl.emptyMsg, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE, app.fUI,
                  RGB(142, 142, 156));
        return;
    }

    int topMargin = pl.title.empty() ? 14 : 40;
    int botMargin = !pl.xlab.empty() ? 50 : (pl.showX ? 34 : 14);
    int left = r.left + (pl.showY ? 96 : 18);
    int top = r.top + topMargin;
    int right = r.right - 18;
    int bottom = r.bottom - botMargin;
    if (right - left < 30 || bottom - top < 20) return;

    size_t ns = pl.series.size();
    std::vector<std::vector<double> > ty(ns);
    double xmin = 0, xmax = 1, ymin = 0, ymax = 1;
    bool has = false;
    for (size_t s = 0; s < ns; ++s) {
        const Series& se = pl.series[s];
        ty[s].assign(se.y.size(), 0.0);
        for (size_t i = 0; i < se.y.size(); ++i) {
            double v = se.y[i];
            ty[s][i] = pl.logY ? std::log10(v > 1e-8 ? v : 1e-8) : v;
            if (!(ty[s][i] == ty[s][i])) continue;
            if (i >= se.x.size()) continue;
            double xv = se.x[i];
            if (!has) {
                xmin = xmax = xv;
                ymin = ymax = ty[s][i];
                has = true;
            } else {
                if (xv < xmin) xmin = xv;
                if (xv > xmax) xmax = xv;
                if (ty[s][i] < ymin) ymin = ty[s][i];
                if (ty[s][i] > ymax) ymax = ty[s][i];
            }
        }
    }
    if (!has) {
        xmin = 0;
        xmax = 1;
        ymin = 0;
        ymax = 1;
    }
    if (pl.fixX) {
        xmin = pl.x0f;
        xmax = pl.x1f;
    }
    if (xmax <= xmin) xmax = xmin + 1;
    if (ymax <= ymin) ymax = ymin + 1;

    int maxTicks = (right - left) / 82;
    if (maxTicks < 3) maxTicks = 3;
    double xs = nice_step(xmax - xmin, maxTicks);
    double ys = nice_step(ymax - ymin, 5);
    double x0 = std::floor(xmin / xs) * xs;
    double x1 = std::ceil(xmax / xs) * xs;
    double y0 = std::floor(ymin / ys) * ys;
    double y1 = std::ceil(ymax / ys) * ys;
    bool decades = false;
    if (pl.logY) {
        double k0 = std::floor(ymin);
        double k1 = std::ceil(ymax);
        if (k1 - k0 >= 2 && k1 - k0 <= 14) {
            y0 = k0;
            y1 = k1;
            ys = 1;
            decades = true;
        }
    }
    if (x1 <= x0) x1 = x0 + xs;
    if (y1 <= y0) y1 = y0 + ys;

    int pw = right - left;
    int ph = bottom - top;
    int xt = (int)lround((x1 - x0) / xs);
    int yt = (int)lround((y1 - y0) / ys);
    if (xt > 30) xt = 30;
    if (yt > 30) yt = 30;

    HPEN gridPen = CreatePen(PS_SOLID, 1, C_GRID);
    HGDIOBJ oldPen = SelectObject(dc, gridPen);
    for (int i = 0; i <= xt; ++i) {
        int x = left + (int)lround((x0 + i * xs - x0) / (x1 - x0) * pw);
        MoveToEx(dc, x, top, 0);
        LineTo(dc, x, bottom);
    }
    for (int i = 0; i <= yt; ++i) {
        int y = bottom - (int)lround((y0 + i * ys - y0) / (y1 - y0) * ph);
        MoveToEx(dc, left, y, 0);
        LineTo(dc, right, y);
    }
    SelectObject(dc, oldPen);
    DeleteObject(gridPen);

    if (pl.showX) {
        for (int i = 0; i <= xt; ++i) {
            double v = x0 + i * xs;
            int x = left + (int)lround((v - x0) / (x1 - x0) * pw);
            RECT tr;
            tr.left = x - 44;
            tr.right = x + 44;
            tr.top = bottom + 6;
            tr.bottom = bottom + 30;
            draw_text(dc, tick_text(v, xs), tr, DT_CENTER | DT_TOP | DT_SINGLELINE, app.fTick,
                      RGB(200, 200, 208));
        }
    }
    if (pl.showY) {
        for (int i = 0; i <= yt; ++i) {
            double v = y0 + i * ys;
            int y = bottom - (int)lround((v - y0) / (y1 - y0) * ph);
            if (decades) {
                draw_pow10(dc, left - 8, y, (int)lround(v));
            } else {
                RECT tr;
                tr.left = r.left + 2;
                tr.right = left - 8;
                tr.top = y - 11;
                tr.bottom = y + 11;
                draw_text(dc, tick_text(v, ys), tr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE, app.fTick,
                          RGB(200, 200, 208));
            }
        }
    }

    frame_rect(dc, RECT{left, top, right, bottom}, C_AXIS);

    HRGN clip = CreateRectRgn(left, top, right + 1, bottom + 1);
    SelectClipRgn(dc, clip);
    for (size_t s = 0; s < ns; ++s) {
        const Series& se = pl.series[s];
        size_t n = se.y.size() < se.x.size() ? se.y.size() : se.x.size();
        if (n < 1) continue;
        int zeroY = bottom - (int)lround((0 - y0) / (y1 - y0) * ph);

        if (se.stem) {
            HPEN pen = CreatePen(PS_SOLID, 1, se.color);
            HGDIOBJ op = SelectObject(dc, pen);
            for (size_t i = 0; i < n; ++i) {
                double v = ty[s][i];
                if (!(v == v)) continue;
                int x = left + (int)lround((se.x[i] - x0) / (x1 - x0) * pw);
                int y = bottom - (int)lround((v - y0) / (y1 - y0) * ph);
                MoveToEx(dc, x, zeroY, 0);
                LineTo(dc, x, y);
            }
            SelectObject(dc, op);
            DeleteObject(pen);
        }

        if (se.line) {
            HPEN pen = CreatePen(PS_SOLID, se.width, se.color);
            HGDIOBJ op = SelectObject(dc, pen);
            if ((int)n > 2 * pw + 4) {
                HPEN thin = CreatePen(PS_SOLID, 1, se.color);
                SelectObject(dc, thin);
                int cols = pw + 1;
                std::vector<int> lo(cols, 0), hi(cols, 0);
                std::vector<char> hit(cols, 0);
                for (size_t i = 0; i < n; ++i) {
                    double v = ty[s][i];
                    if (!(v == v)) continue;
                    int c = (int)lround((se.x[i] - x0) / (x1 - x0) * pw);
                    if (c < 0 || c > pw) continue;
                    int y = bottom - (int)lround((v - y0) / (y1 - y0) * ph);
                    if (!hit[c]) {
                        lo[c] = hi[c] = y;
                        hit[c] = 1;
                    } else {
                        if (y < lo[c]) lo[c] = y;
                        if (y > hi[c]) hi[c] = y;
                    }
                }
                for (int c = 0; c < cols; ++c) {
                    if (!hit[c]) continue;
                    MoveToEx(dc, left + c, lo[c], 0);
                    LineTo(dc, left + c, hi[c] + 1);
                }
                SelectObject(dc, pen);
                DeleteObject(thin);
            } else {
                std::vector<POINT> pts;
                pts.reserve(n);
                for (size_t i = 0; i < n; ++i) {
                    double v = ty[s][i];
                    if (!(v == v)) continue;
                    POINT pt;
                    pt.x = left + (int)lround((se.x[i] - x0) / (x1 - x0) * pw);
                    pt.y = bottom - (int)lround((v - y0) / (y1 - y0) * ph);
                    pts.push_back(pt);
                }
                if (pts.size() >= 2) Polyline(dc, pts.data(), (int)pts.size());
            }
            SelectObject(dc, op);
            DeleteObject(pen);
        }

        if (se.marker) {
            HPEN pen = CreatePen(PS_SOLID, 2, se.color);
            HGDIOBJ op = SelectObject(dc, pen);
            HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
            for (size_t i = 0; i < n; ++i) {
                double v = ty[s][i];
                if (!(v == v)) continue;
                int x = left + (int)lround((se.x[i] - x0) / (x1 - x0) * pw);
                int y = bottom - (int)lround((v - y0) / (y1 - y0) * ph);
                Ellipse(dc, x - 4, y - 4, x + 4, y + 4);
            }
            SelectObject(dc, ob);
            SelectObject(dc, op);
            DeleteObject(pen);
        }
    }
    SelectClipRgn(dc, 0);
    DeleteObject(clip);

    if (!pl.title.empty()) {
        RECT ttl;
        ttl.left = r.left;
        ttl.right = r.right;
        ttl.top = r.top + 8;
        ttl.bottom = r.top + 36;
        draw_text(dc, pl.title, ttl, DT_CENTER | DT_TOP | DT_SINGLELINE, app.fBold, C_TEXT);
    }
    if (!pl.xlab.empty()) {
        RECT xl;
        xl.left = left;
        xl.right = right;
        xl.top = bottom + 20;
        xl.bottom = bottom + 46;
        draw_text(dc, pl.xlab, xl, DT_CENTER | DT_TOP | DT_SINGLELINE, app.fUI, RGB(214, 214, 222));
    }
    if (!pl.ylab.empty()) {
        HFONT rot = make_font(11, false);
        LOGFONTW lf;
        GetObjectW(rot, sizeof(lf), &lf);
        lf.lfEscapement = 900;
        lf.lfOrientation = 900;
        HFONT rf = CreateFontIndirectW(&lf);
        DeleteObject(rot);
        SIZE sz;
        HGDIOBJ of = SelectObject(dc, rf);
        GetTextExtentPoint32W(dc, pl.ylab.c_str(), (int)pl.ylab.size(), &sz);
        int oldMode = SetBkMode(dc, TRANSPARENT);
        COLORREF oldC = SetTextColor(dc, RGB(214, 214, 222));
        UINT oldAlign = SetTextAlign(dc, TA_LEFT | TA_BASELINE);
        TextOutW(dc, r.left + 10, (top + bottom) / 2 + sz.cx / 2, pl.ylab.c_str(), (int)pl.ylab.size());
        SetTextAlign(dc, oldAlign);
        SetTextColor(dc, oldC);
        SetBkMode(dc, oldMode);
        SelectObject(dc, of);
        DeleteObject(rf);
    }

    if (pl.legendPos >= 0 && ns > 0) {
        int wmax = 0;
        int cnt = 0;
        for (size_t s = 0; s < ns; ++s) {
            if (pl.series[s].name.empty()) continue;
            SIZE sz;
            HGDIOBJ of = SelectObject(dc, app.fTick);
            GetTextExtentPoint32W(dc, pl.series[s].name.c_str(), (int)pl.series[s].name.size(), &sz);
            SelectObject(dc, of);
            if (sz.cx > wmax) wmax = sz.cx;
            ++cnt;
        }
        if (cnt > 0) {
            int lw = wmax + 46;
            int lh = cnt * 22 + 10;
            int lx, ly;
            if (pl.legendPos == 0) {
                lx = right - lw - 8;
                ly = top + 8;
            } else if (pl.legendPos == 1) {
                lx = left + 8;
                ly = top + 8;
            } else if (pl.legendPos == 2) {
                lx = right - lw - 8;
                ly = bottom - lh - 8;
            } else {
                lx = left + 8;
                ly = bottom - lh - 8;
            }
            RECT lr = {lx, ly, lx + lw, ly + lh};
            round_panel(dc, lr, RGB(30, 30, 35), C_BORDER, 4);
            int yy = ly + 5;
            for (size_t s = 0; s < ns; ++s) {
                if (pl.series[s].name.empty()) continue;
                HPEN pen = CreatePen(PS_SOLID, 2, pl.series[s].color);
                HGDIOBJ op = SelectObject(dc, pen);
                MoveToEx(dc, lx + 6, yy + 11, 0);
                LineTo(dc, lx + 30, yy + 11);
                if (pl.series[s].marker) {
                    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
                    Ellipse(dc, lx + 14, yy + 7, lx + 22, yy + 15);
                    SelectObject(dc, ob);
                }
                SelectObject(dc, op);
                DeleteObject(pen);
                RECT tr = {lx + 30, yy, lx + lw - 4, yy + 22};
                draw_text(dc, pl.series[s].name, tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE, app.fTick,
                          C_TEXT);
                yy += 22;
            }
        }
    }
}

static void draw_table(HDC dc, RECT r) {
    const wchar_t* head[6] = {L"Tech", L"MSE (noisy)", L"SNRout (noisy)", L"SQNR (no noise)", L"BER",
                              L"Rate kbps"};
    double wts[6] = {70, 130, 145, 145, 110, 100};
    double sum = 0;
    for (int i = 0; i < 6; ++i) sum += wts[i];
    int totalW = r.right - r.left;
    int rowH = (r.bottom - r.top) / 6;
    if (rowH < 18) rowH = 18;

    round_panel(dc, r, C_INSET, C_BORDER, 6);
    int colX[7];
    int x = r.left;
    for (int i = 0; i < 6; ++i) {
        colX[i] = x;
        x += (int)lround(wts[i] / sum * totalW);
    }
    colX[6] = r.right;

    for (int row = 0; row < 6; ++row) {
        int y0 = r.top + row * rowH;
        int y1 = y0 + rowH;
        if (row == 0) {
            RECT hr = {r.left, y0, r.right, y1};
            fill_rect(dc, hr, RGB(38, 38, 44));
        }
        for (int c = 0; c < 6; ++c) {
            RECT cell = {colX[c], y0, colX[c + 1], y1};
            std::wstring txt;
            if (row == 0) {
                txt = head[c];
            } else {
                int k = row - 1;
                if (c == 0) txt = TECH_NAMES[k];
                else if (!app.has[k]) txt = L"-";
                else if (c == 1) txt = fmt(L"%.3e", pulse::mse_of(app.m, app.res[k].rec));
                else if (c == 2) txt = fmt(L"%.2f", pulse::sqnr_of(app.m, app.res[k].rec));
                else if (c == 3) txt = fmt(L"%.2f", pulse::sqnr_of(app.m, app.res[k].recq));
                else if (c == 4) txt = ber_text(app.res[k].ber);
                else txt = rate_text(app.res[k].rate);
            }
            if (row > 0 && c == 0) {
                HPEN pen = CreatePen(PS_SOLID, 1, TECH_COL[row - 1]);
                HGDIOBJ op = SelectObject(dc, pen);
                MoveToEx(dc, cell.left + 6, y0 + rowH / 2, 0);
                LineTo(dc, cell.left + 16, y0 + rowH / 2);
                SelectObject(dc, op);
                DeleteObject(pen);
            }
            RECT tc = cell;
            UINT fl = DT_VCENTER | DT_SINGLELINE;
            if (c == 0) {
                tc.left += (row == 0) ? 8 : 22;
                fl |= DT_LEFT;
            } else {
                tc.right -= 12;
                fl |= DT_RIGHT;
            }
            draw_text(dc, txt, tc, fl, row == 0 ? app.fSmall : app.fUI,
                      row == 0 ? C_DIM : C_TEXT);
        }
        if (row > 0) {
            HPEN pen = CreatePen(PS_SOLID, 1, RGB(44, 44, 52));
            HGDIOBJ op = SelectObject(dc, pen);
            MoveToEx(dc, r.left + 1, y0, 0);
            LineTo(dc, r.right - 1, y0);
            SelectObject(dc, op);
            DeleteObject(pen);
        }
    }
}
struct ParamRow {
    int group;
    const wchar_t* label;
    int field;
};

static const wchar_t* GROUP_NAMES[6] = {L"SIGNAL", L"CHANNEL", L"FRAMING", L"PWM", L"PPM", L"DM"};

static const ParamRow PARAM_ROWS[13] = {
    {0, L"Fs (Hz)", -1},
    {0, L"Duration (s)", -2},
    {0, L"Bits", F_NB},
    {1, L"SNR (dB)", F_SNR},
    {1, L"Noise", -3},
    {2, L"L", F_L},
    {2, L"R", F_R},
    {3, L"W0", F_W0},
    {3, L"W1", F_W1},
    {4, L"PW", F_PW},
    {4, L"P0", F_P0},
    {4, L"P1", F_P1},
    {5, L"delta", F_DELTA},
};

static void place(HWND h, int x, int y, int w, int hh, bool show) {
    if (!h) return;
    SetWindowPos(h, 0, x, y, w, hh, SWP_NOZORDER | SWP_NOACTIVATE | (show ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
}

static int text_h(HFONT f) {
    HDC dc = GetDC(app.hwnd);
    HGDIOBJ of = SelectObject(dc, f);
    TEXTMETRICW tm;
    GetTextMetricsW(dc, &tm);
    int h = tm.tmHeight;
    SelectObject(dc, of);
    ReleaseDC(app.hwnd, dc);
    return h;
}

static int text_w(HFONT f, const wchar_t* t) {
    HDC dc = GetDC(app.hwnd);
    HGDIOBJ of = SelectObject(dc, f);
    SIZE sz;
    sz.cx = 0;
    GetTextExtentPoint32W(dc, t, (int)wcslen(t), &sz);
    SelectObject(dc, of);
    ReleaseDC(app.hwnd, dc);
    return sz.cx;
}

static int param_row_offset(int row) {
    int y = 0;
    int g = -1;
    for (int i = 0; i <= row; ++i) {
        if (PARAM_ROWS[i].group != g) {
            if (g >= 0) y += app.grpGap;
            y += app.hdrH;
            g = PARAM_ROWS[i].group;
        }
        if (i == row) return y;
        y += app.rowH;
    }
    return y;
}

static int param_row_y(int row) {
    return app.rcParamView.top + param_row_offset(row) - app.scrollY;
}

static int params_content_height() {
    return param_row_offset(12) + app.rowH + 16;
}

static void layout() {
    RECT cr;
    GetClientRect(app.hwnd, &cr);
    int W = cr.right;
    int H = cr.bottom;
    int margin = 20;
    int th = text_h(app.fUI);
    int labelW = 0;
    for (int i = 0; i < 13; ++i) {
        int w = text_w(app.fUI, PARAM_ROWS[i].label);
        if (w > labelW) labelW = w;
    }
    labelW += 12;
    int boxW = text_w(app.fUI, L"0000.00") + 34;
    if (boxW < 118) boxW = 118;
    int bwDefaults = text_w(app.fUI, L"Defaults") + 28;
    int bwRun = text_w(app.fUI, L"Run") + 28;
    int bwRunAll = text_w(app.fUI, L"Run all five") + 28;
    int rowW = 32 + bwDefaults + bwRun + bwRunAll + 16;
    int leftW = 16 + labelW + 14 + boxW + 32;
    if (leftW < 320) leftW = 320;
    if (leftW < rowW) leftW = rowW;

    app.boxH = th + 10;
    app.rowH = app.boxH + 10;
    app.hdrH = th + 8;
    app.grpGap = 6;
    int btnH = th + 24;
    int fileH = th + 12;
    app.audioH = PANEL_HEAD + 8 + fileH + 14 + btnH + 16;
    if (app.audioH > H / 3) app.audioH = H / 3;

    app.rcAudio.left = margin;
    app.rcAudio.top = margin;
    app.rcAudio.right = margin + leftW;
    app.rcAudio.bottom = margin + app.audioH;

    app.rcFile.left = margin + 16;
    app.rcFile.top = app.rcAudio.top + PANEL_HEAD + 8;
    app.rcFile.right = margin + leftW - 16;
    app.rcFile.bottom = app.rcFile.top + fileH;
    place(app.lblFile, app.rcFile.left, app.rcFile.top, app.rcFile.right - app.rcFile.left, fileH, true);

    int audioBtnY = app.rcAudio.bottom - 16 - btnH;
    int audioBtnW = (leftW - 40) / 2;
    place(app.btnLoad, margin + 16, audioBtnY, audioBtnW, btnH, true);
    place(app.btnRecord, margin + 24 + audioBtnW, audioBtnY, audioBtnW, btnH, true);

    int runY = H - margin - btnH;
    app.rcParams.left = margin;
    app.rcParams.top = app.rcAudio.bottom + 14;
    app.rcParams.right = margin + leftW;
    app.rcParams.bottom = runY - 14;
    app.rcParamView.left = app.rcParams.left + 2;
    app.rcParamView.top = app.rcParams.top + PANEL_HEAD;
    app.rcParamView.right = app.rcParams.right - 14;
    app.rcParamView.bottom = app.rcParams.bottom - 10;

    int viewH = app.rcParamView.bottom - app.rcParamView.top;
    if (viewH < 60) viewH = 60;
    int contentH = params_content_height();
    app.scrollMax = contentH > viewH ? contentH - viewH : 0;
    if (app.scrollY > app.scrollMax) app.scrollY = app.scrollMax;
    if (app.scrollY < 0) app.scrollY = 0;

    int boxL = app.rcParams.left + 16 + labelW + 14;
    int boxR = app.rcParamView.right - 8;
    for (int i = 0; i < 13; ++i) {
        int y = param_row_y(i);
        int f = PARAM_ROWS[i].field;
        bool inside = (y >= app.rcParamView.top) && (y + app.rowH <= app.rcParamView.bottom);
        if (f >= 0) {
            app.rcEdit[f] = RECT{boxL, y + 5, boxR, y + 5 + app.boxH};
            place(app.edit[f], boxL + 2, y + 6, boxR - boxL - 4, app.boxH - 2, inside);
        } else if (f == -3) {
            app.rcNoise = RECT{boxL, y + 5, boxR, y + 5 + app.boxH};
        }
    }

    place(app.btnDefaults, margin, runY, bwDefaults, btnH, true);
    place(app.btnRun, margin + bwDefaults + 8, runY, bwRun, btnH, true);
    place(app.btnRunAll, margin + bwDefaults + bwRun + 16, runY, bwRunAll, btnH, true);

    int rx0 = margin + leftW + 18;
    int ry0 = margin;
    int rx1 = W - margin;
    int ry1 = H - margin;
    app.rcTabs = RECT{rx0, ry0, rx1, ry0 + 44};
    app.rcPanel = RECT{rx0, ry0 + 44, rx1, ry1};

    HDC dc = GetDC(app.hwnd);
    HGDIOBJ of = SelectObject(dc, app.fHdr);
    int tw[TAB_COUNT];
    int total = 0;
    for (int i = 0; i < TAB_COUNT; ++i) {
        const wchar_t* name = (i == TAB_SIGNAL) ? L"Signal"
                              : (i < 6)       ? TECH_NAMES[i - 1]
                                              : L"Comparison";
        SIZE sz;
        GetTextExtentPoint32W(dc, name, (int)wcslen(name), &sz);
        tw[i] = sz.cx + 36;
        total += tw[i];
    }
    SelectObject(dc, of);
    ReleaseDC(app.hwnd, dc);
    int avail = rx1 - rx0;
    if (total > avail) {
        for (int i = 0; i < TAB_COUNT; ++i) tw[i] = avail / TAB_COUNT;
    }
    int tx = rx0;
    for (int i = 0; i < TAB_COUNT; ++i) {
        app.tabRect[i] = RECT{tx, ry0, tx + tw[i], ry0 + 44};
        tx += tw[i];
    }

    int cx = app.rcPanel.left + 14;
    int cy = app.rcPanel.top + 14;
    int cw = (app.rcPanel.right - 14) - cx;
    int ch = (app.rcPanel.bottom - 14) - cy;

    if (app.tab == TAB_SIGNAL) {
        int hh = (ch - 14) / 2;
        app.rcOrig = RECT{cx, cy, cx + cw, cy + hh};
        app.rcZoom = RECT{cx, cy + hh + 14, cx + cw, cy + ch};
    } else if (app.tab < 6) {
        int pairH = (int)((ch - 46 - 14 - 40) * 0.5);
        int half = (cw - 14) / 2;
        app.rcTx = RECT{cx, cy, cx + half, cy + pairH};
        app.rcRx = RECT{cx + half + 14, cy, cx + cw, cy + pairH};
        app.rcRecon = RECT{cx, cy + pairH + 46, cx + cw, cy + ch - 54};
        app.rcButtons = RECT{cx, cy + ch - 40, cx + cw, cy + ch};
        int bw = (cw - 24) / 3;
        place(app.btnPlayO, cx, app.rcButtons.top, bw, 40, true);
        place(app.btnPlayR, cx + bw + 12, app.rcButtons.top, bw, 40, true);
        place(app.btnSave, cx + 2 * (bw + 12), app.rcButtons.top, cw - 2 * (bw + 12), 40, true);
        place(app.btnSweep, 0, 0, 0, 0, false);
    } else {
        app.rcTable = RECT{cx, cy, cx + cw, cy + 216};
        app.rcTheory = RECT{cx, cy + 222, cx + cw, cy + 254};
        int by = cy + ch - 40;
        app.rcButtons = RECT{cx, by, cx + cw, cy + ch};
        place(app.btnSweep, cx, by, 260, 40, true);
        place(app.btnPlayO, 0, 0, 0, 0, false);
        place(app.btnPlayR, 0, 0, 0, 0, false);
        place(app.btnSave, 0, 0, 0, 0, false);
        int y0 = cy + 262;
        int y1 = by - 16;
        int halfH = (int)((y1 - y0 - 14) * 0.58);
        int halfW = (cw - 12) / 2;
        app.rcMse = RECT{cx, y0, cx + halfW, y0 + halfH};
        app.rcSnr = RECT{cx + halfW + 12, y0, cx + cw, y0 + halfH};
        app.rcBer = RECT{cx, y0 + halfH + 14, cx + cw, y1};
    }
}

static void draw_panel(HDC dc, const RECT& r, const wchar_t* title) {
    round_panel(dc, r, C_PANEL, C_BORDER, 8);
    if (title) {
        RECT tr = {r.left + 16, r.top + 6, r.right - 16, r.top + PANEL_HEAD - 4};
        draw_text(dc, title, tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE, app.fBold, C_TEXT);
        HPEN pen = CreatePen(PS_SOLID, 1, C_BORDER);
        HGDIOBJ op = SelectObject(dc, pen);
        MoveToEx(dc, r.left + 14, r.top + PANEL_HEAD, 0);
        LineTo(dc, r.right - 14, r.top + PANEL_HEAD);
        SelectObject(dc, op);
        DeleteObject(pen);
    }
}

static std::wstring field_value(int field) {
    switch (field) {
    case -1: return L"8000";
    case -2: return app.m.empty() ? std::wstring(L"-") : fmt(L"%.2f", (double)app.m.size() / FS);
    default: return L"";
    }
}

static void draw_params(HDC dc) {
    int boxL = app.rcParams.left + 16 + text_w(app.fUI, L"Duration (s)") + 26;
    int boxR = app.rcParamView.right - 8;
    HRGN clip = CreateRectRgn(app.rcParamView.left, app.rcParamView.top, app.rcParamView.right,
                              app.rcParamView.bottom);
    SelectClipRgn(dc, clip);
    int lastGroup = -1;
    for (int i = 0; i < 13; ++i) {
        const ParamRow& row = PARAM_ROWS[i];
        int y = param_row_y(i);
        if (row.group != lastGroup) {
            RECT hr = {app.rcParams.left + 16, y - app.hdrH, app.rcParams.right - 16, y - 4};
            draw_text(dc, GROUP_NAMES[row.group], hr, DT_LEFT | DT_BOTTOM | DT_SINGLELINE, app.fHdr,
                      C_DIM);
            lastGroup = row.group;
        }
        if (y + app.rowH < app.rcParamView.top || y > app.rcParamView.bottom) continue;
        RECT lr = {app.rcParams.left + 16, y, boxL - 12, y + app.rowH - 1};
        draw_text(dc, row.label, lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE, app.fUI, C_DIM);

        if (row.field == -1 || row.field == -2) {
            RECT br = {boxL, y + 5, boxR, y + 5 + app.boxH};
            round_panel(dc, br, C_INSET, RGB(46, 46, 54), 5);
            RECT tr = br;
            tr.left += 10;
            draw_text(dc, field_value(row.field), tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE, app.fUI,
                      RGB(126, 126, 138));
        } else if (row.field == -3) {
            RECT br = app.rcNoise;
            round_panel(dc, br, C_INSET, RGB(46, 46, 54), 5);
            int ph = app.boxH - 10;
            if (ph > 26) ph = 26;
            int py = br.top + (app.boxH - ph) / 2;
            RECT pill = {br.left + 6, py, br.left + 6 + 56, py + ph};
            bool on = app.noiseOn;
            round_panel(dc, pill, on ? C_ACCENT : RGB(34, 34, 42), on ? C_ACCENT : RGB(70, 70, 82),
                        ph / 2);
            int knob = ph - 8;
            int kx = on ? pill.right - 4 - knob : pill.left + 4;
            HBRUSH kb = CreateSolidBrush(on ? RGB(255, 255, 255) : RGB(124, 124, 138));
            HGDIOBJ ob = SelectObject(dc, kb);
            HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
            Ellipse(dc, kx, py + 4, kx + knob, py + 4 + knob);
            SelectObject(dc, op);
            SelectObject(dc, ob);
            DeleteObject(kb);
            RECT tr = {pill.right + 14, br.top, br.right - 10, br.bottom};
            draw_text(dc, on ? L"ON" : L"OFF", tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE, app.fBold,
                      on ? C_ACCENT : C_DIM);
        } else if (row.field >= 0) {
            RECT br = app.rcEdit[row.field];
            bool focused = (GetFocus() == app.edit[row.field]);
            round_panel(dc, br, C_INSET, focused ? C_ACCENT : RGB(46, 46, 54), 5);
        }
    }
    SelectClipRgn(dc, 0);
    DeleteObject(clip);

    if (app.scrollMax > 0) {
        int x = app.rcParams.right - 14;
        RECT track = {x, app.rcParamView.top, x + 8, app.rcParamView.bottom};
        round_panel(dc, track, RGB(26, 26, 32), RGB(40, 40, 48), 4);
        int vh = app.rcParamView.bottom - app.rcParamView.top;
        int contentH = params_content_height();
        int th = contentH > 0 ? vh * vh / contentH : vh;
        if (th < 48) th = 48;
        int ty = app.rcParamView.top + (vh - th) * app.scrollY / (app.scrollMax ? app.scrollMax : 1);
        RECT thumb = {x, ty, x + 8, ty + th};
        round_panel(dc, thumb, RGB(104, 104, 118), RGB(104, 104, 118), 4);
    }
}

static void paint_all(HDC dc, int W, int H) {
    RECT full = {0, 0, W, H};
    fill_rect(dc, full, C_BG);

    draw_panel(dc, app.rcAudio, L"Audio");
    draw_panel(dc, app.rcParams, L"Parameters");
    draw_params(dc);
    draw_panel(dc, app.rcPanel, 0);

    for (int i = 0; i < TAB_COUNT; ++i) {
        RECT tr = app.tabRect[i];
        bool active = (i == app.tab);
        const wchar_t* name = (i == TAB_SIGNAL) ? L"Signal"
                              : (i < 6)       ? TECH_NAMES[i - 1]
                                              : L"Comparison";
        RECT tt = {tr.left, tr.top + 2, tr.right, tr.bottom - 8};
        draw_text(dc, name, tt, DT_CENTER | DT_VCENTER | DT_SINGLELINE, app.fHdr,
                  active ? C_TEXT : C_DIM);
        if (active) {
            SIZE sz;
            HGDIOBJ of = SelectObject(dc, app.fHdr);
            GetTextExtentPoint32W(dc, name, (int)wcslen(name), &sz);
            SelectObject(dc, of);
            int mid = (tr.left + tr.right) / 2;
            int half = sz.cx / 2 + 4;
            COLORREF c = (i >= 1 && i <= 5) ? TECH_COL[i - 1] : C_ACCENT;
            HBRUSH b = CreateSolidBrush(c);
            RECT ur = {mid - half, tr.bottom - 7, mid + half, tr.bottom - 3};
            FillRect(dc, &ur, b);
            DeleteObject(b);
        }
    }
    HPEN line = CreatePen(PS_SOLID, 1, C_BORDER);
    HGDIOBJ ol = SelectObject(dc, line);
    MoveToEx(dc, app.rcTabs.left, app.rcTabs.bottom - 1, 0);
    LineTo(dc, app.rcTabs.right, app.rcTabs.bottom - 1);
    SelectObject(dc, ol);
    DeleteObject(line);
}

static void build_orig_plot(Plot& pl) {
    pl.title = L"Original recording";
    pl.xlab = L"t (s)";
    pl.ylab = L"amplitude";
    pl.legendPos = -1;
    pl.rc = app.rcOrig;
    if (app.raw.empty() || app.rawRate <= 0) return;
    Series s;
    s.color = COL_BLUE;
    s.line = true;
    size_t n = app.raw.size();
    s.x.resize(n);
    s.y.resize(n);
    double inv = 1.0 / app.rawRate;
    for (size_t i = 0; i < n; ++i) {
        s.x[i] = i * inv;
        s.y[i] = app.raw[i];
    }
    pl.series.push_back(s);
}

static void build_zoom_plot(Plot& pl) {
    pl.title = L"Prepared message and its samples (zoom)";
    pl.xlab = L"t (s)";
    pl.ylab = L"";
    pl.legendPos = -1;
    pl.rc = app.rcZoom;
    if (app.m.empty()) return;
    double t0 = 0.9;
    double t1 = 0.91;
    size_t i0 = (size_t)(t0 * FS);
    size_t i1 = (size_t)(t1 * FS);
    if (i1 >= app.m.size()) {
        i1 = app.m.size() - 1;
        i0 = (i1 > 80) ? i1 - 80 : 0;
    }
    if (i0 >= i1) return;
    Series stem, line, dots;
    stem.color = COL_ORANGE;
    stem.line = false;
    stem.stem = true;
    line.color = COL_BLUE;
    line.line = true;
    dots.color = COL_ORANGE;
    dots.line = false;
    dots.marker = true;
    for (size_t i = i0; i <= i1; ++i) {
        double t = (double)i / FS;
        stem.x.push_back(t);
        stem.y.push_back(app.m[i]);
        line.x.push_back(t);
        line.y.push_back(app.m[i]);
        dots.x.push_back(t);
        dots.y.push_back(app.m[i]);
    }
    pl.series.push_back(stem);
    pl.series.push_back(line);
    pl.series.push_back(dots);
}

static void build_tx_plot(Plot& pl, int k, bool received) {
    pl.rc = received ? app.rcRx : app.rcTx;
    if (received) {
        if (app.p.noise) pl.title = fmt(L"%s received (SNR %g dB)", TECH_NAMES[k], app.p.snr);
        else pl.title = fmt(L"%s received", TECH_NAMES[k]);
    } else {
        pl.title = fmt(L"%s transmitted", TECH_NAMES[k]);
    }
    pl.xlab = L"t (ms)";
    pl.ylab = L"amplitude";
    pl.legendPos = -1;
    if (!app.has[k]) {
        pl.emptyMsg = L"Press Run to see this";
        return;
    }
    const Vec& v = received ? app.res[k].rx : app.res[k].tx;
    if (v.empty()) return;
    int L = app.resL[k];
    if (L < 1) L = 64;
    double scale = 1000.0 / ((double)FS * L);
    Series s;
    s.color = TECH_COL[k];
    s.width = received ? 1 : 2;
    s.line = true;
    for (size_t i = 0; i < v.size(); ++i) {
        double t = i * scale;
        if (t < 900.0) continue;
        if (t > 900.8) break;
        s.x.push_back(t);
        s.y.push_back(v[i]);
    }
    if (!s.x.empty()) pl.series.push_back(s);
}

static void build_recon_plot(Plot& pl, int k) {
    double mse = app.has[k] ? pulse::mse_of(app.m, app.res[k].rec) : 0.0;
    pl.title = app.has[k] ? fmt(L"%s: MSE = %.2e", TECH_NAMES[k], mse) : std::wstring(TECH_NAMES[k]);
    pl.xlab = L"t (s)";
    pl.ylab = L"";
    pl.legendPos = 0;
    pl.rc = app.rcRecon;
    if (!app.has[k]) return;
    const Vec& y = app.res[k].rec;
    size_t n = app.m.size();
    if (n == 0 || y.empty()) return;
    pl.fixX = true;
    pl.x0f = 0.0;
    pl.x1f = (double)n / FS;
    Series a, b;
    a.color = COL_BLUE;
    a.name = L"original";
    a.width = 2;
    b.color = COL_ORANGE;
    b.name = L"reconstructed";
    b.width = 1;
    a.x.resize(n);
    a.y.resize(n);
    b.x.resize(n);
    b.y.resize(n);
    for (size_t i = 0; i < n; ++i) {
        double t = (double)i / FS;
        a.x[i] = t;
        a.y[i] = app.m[i];
        b.x[i] = t;
        b.y[i] = (i < y.size()) ? y[i] : 0.0;
    }
    pl.series.push_back(a);
    pl.series.push_back(b);
}

static void build_sweep_plot(Plot& pl, int kind) {
    pl.logY = (kind != 1);
    pl.rc = (kind == 0) ? app.rcMse : (kind == 1 ? app.rcSnr : app.rcBer);
    pl.legendPos = (kind == 1) ? -1 : 0;
    pl.xlab = L"channel SNR (dB)";
    if (kind == 0) {
        pl.title = L"MSE vs SNR";
        pl.ylab = L"MSE";
    } else if (kind == 1) {
        pl.title = L"Output SNR vs SNR";
        pl.ylab = L"output SNR (dB)";
    } else {
        pl.title = L"BER vs SNR";
        pl.ylab = L"BER";
    }
    if (!app.sweepDone) {
        pl.emptyMsg = L"Run noise sweep to see this";
        return;
    }
    int n = (int)app.sweepX.size();
    if (kind == 2) {
        for (int j = 0; j < 2; ++j) {
            int k = (j == 0) ? 3 : 4;
            Series s;
            s.color = TECH_COL[k];
            s.name = TECH_NAMES[k];
            s.line = true;
            s.marker = true;
            s.x = app.sweepX;
            s.y = app.sweepBer[j];
            if ((int)s.y.size() > n) s.y.resize(n);
            pl.series.push_back(s);
        }
        return;
    }
    for (int k = 0; k < 5; ++k) {
        Series s;
        s.color = TECH_COL[k];
        s.name = TECH_NAMES[k];
        s.line = true;
        s.marker = true;
        s.x = app.sweepX;
        s.y = (kind == 0) ? app.sweepMse[k] : app.sweepSnr[k];
        if ((int)s.y.size() > n) s.y.resize(n);
        pl.series.push_back(s);
    }
}

static void paint_content(HDC dc) {
    if (app.tab == TAB_SIGNAL) {
        Plot p1, p2;
        build_orig_plot(p1);
        build_zoom_plot(p2);
        draw_plot(dc, p1);
        draw_plot(dc, p2);
    } else if (app.tab < 6) {
        int k = app.tab - 1;
        Plot p1, p2, p3;
        build_tx_plot(p1, k, false);
        build_tx_plot(p2, k, true);
        build_recon_plot(p3, k);
        draw_plot(dc, p1);
        draw_plot(dc, p2);
        draw_plot(dc, p3);
    } else {
        draw_table(dc, app.rcTable);
        double th = 6.02 * app.p.NB + 1.76;
        draw_text(dc, fmt(L"PCM theoretical SQNR for full-scale sine = %.2f dB (6.02*NB+1.76)", th),
                  app.rcTheory, DT_LEFT | DT_VCENTER | DT_SINGLELINE, app.fUI, C_DIM);
        Plot p1, p2, p3;
        build_sweep_plot(p1, 0);
        build_sweep_plot(p2, 1);
        build_sweep_plot(p3, 2);
        draw_plot(dc, p1);
        draw_plot(dc, p2);
        draw_plot(dc, p3);
    }
}

struct SweepData {
    std::vector<double> x;
    std::vector<double> mse[5];
    std::vector<double> snr[5];
    std::vector<double> ber[2];
};

static SweepData sweepPending;

static const wchar_t* FIELD_NAMES[10] = {L"Bits", L"SNR (dB)", L"L", L"R", L"W0",
                                         L"W1", L"PW", L"P0", L"P1", L"delta"};
static const double FIELD_LO[10] = {2, 0, 20, 2, 0, 0.05, 1, 0, 1, 0.001};
static const double FIELD_HI[10] = {12, 60, 512, 16, 0.9, 1, 64, 200, 512, 1};
static const bool FIELD_INT[10] = {true, false, true, true, false, false, true, true, true, false};

static void set_edit_value(int i, double v) {
    if (!app.edit[i]) return;
    std::wstring s = FIELD_INT[i] ? fmt(L"%d", (int)lround(v)) : fmt(L"%g", v);
    wchar_t cur[64];
    cur[0] = 0;
    GetWindowTextW(app.edit[i], cur, 64);
    if (s != cur) SetWindowTextW(app.edit[i], s.c_str());
}

static void apply_defaults() {
    app.p = Params();
    double vals[10];
    vals[F_NB] = app.p.NB;
    vals[F_SNR] = app.p.snr;
    vals[F_L] = app.p.L;
    vals[F_R] = app.p.R;
    vals[F_W0] = app.p.W0;
    vals[F_W1] = app.p.W1;
    vals[F_PW] = app.p.PW;
    vals[F_P0] = app.p.P0;
    vals[F_P1] = app.p.P1;
    vals[F_DELTA] = app.p.delta;
    for (int i = 0; i < 10; ++i) set_edit_value(i, vals[i]);
    app.noiseOn = true;
}

static bool read_params() {
    double vals[10];
    for (int i = 0; i < 10; ++i) {
        wchar_t buf[64];
        buf[0] = 0;
        GetWindowTextW(app.edit[i], buf, 64);
        wchar_t* end = 0;
        double v = wcstod(buf, &end);
        if (end == buf || !(v == v)) {
            fail(fmt(L"%s must be a number.", FIELD_NAMES[i]));
            SetFocus(app.edit[i]);
            return false;
        }
        if (v < FIELD_LO[i]) v = FIELD_LO[i];
        if (v > FIELD_HI[i]) v = FIELD_HI[i];
        if (FIELD_INT[i]) v = (double)lround(v);
        vals[i] = v;
        set_edit_value(i, v);
    }
    app.p.NB = (int)vals[F_NB];
    app.p.snr = vals[F_SNR];
    app.p.L = (int)vals[F_L];
    app.p.R = (int)vals[F_R];
    app.p.W0 = vals[F_W0];
    app.p.W1 = vals[F_W1];
    app.p.PW = (int)vals[F_PW];
    app.p.P0 = (int)vals[F_P0];
    app.p.P1 = (int)vals[F_P1];
    app.p.delta = vals[F_DELTA];
    app.p.noise = app.noiseOn;
    return true;
}

static bool check_params() {
    const Params& v = app.p;
    if (v.L % 2 != 0) {
        fail(L"L must be an even number.");
        return false;
    }
    if (v.NB < 1 || v.L % v.NB != 0) {
        fail(L"L must be divisible by NB. Try L = 64.");
        return false;
    }
    if (v.R < 1 || v.L % v.R != 0) {
        fail(L"L must be divisible by R. Try L = 64.");
        return false;
    }
    if (v.W1 <= v.W0) {
        fail(L"W1 must be larger than W0.");
        return false;
    }
    if (v.P1 <= v.P0) {
        fail(L"P1 must be larger than P0.");
        return false;
    }
    if (v.P1 + v.PW > v.L - 1) {
        fail(L"P1 + PW must be smaller than L.");
        return false;
    }
    if ((double)app.m.size() * v.L > 24000000.0) {
        fail(L"L is too large for this recording. Use a smaller L or a shorter recording.");
        return false;
    }
    return true;
}

static void update_p1() {
    wchar_t buf[64];
    buf[0] = 0;
    GetWindowTextW(app.edit[F_L], buf, 64);
    double L = wcstod(buf, 0);
    buf[0] = 0;
    GetWindowTextW(app.edit[F_PW], buf, 64);
    double PW = wcstod(buf, 0);
    double val = L - PW - 2;
    if (val < FIELD_LO[F_P1]) val = FIELD_LO[F_P1];
    if (val > FIELD_HI[F_P1]) val = FIELD_HI[F_P1];
    set_edit_value(F_P1, (double)lround(val));
}

static void run_one(int k) {
    unsigned seed = (unsigned)std::chrono::system_clock::now().time_since_epoch().count();
    std::mt19937 rng(seed);
    app.res[k] = pulse::run_tech(k + 1, app.m, app.p, rng);
    app.resL[k] = (k == 4 && app.p.R > 0) ? (app.p.L / app.p.R) : app.p.L;
    if (app.resL[k] < 1) app.resL[k] = 1;
    app.has[k] = true;
}

static void on_run_all();

static void on_run() {
    if (app.m.empty()) {
        fail(L"Load a file or record first.");
        return;
    }
    if (app.tab == TAB_COMPARE || app.tab == TAB_SIGNAL) {
        on_run_all();
        return;
    }
    if (!read_params()) return;
    if (!check_params()) return;
    SetCursor(LoadCursorW(0, IDC_WAIT));
    run_one(app.tab - 1);
    SetCursor(LoadCursorW(0, IDC_ARROW));
    InvalidateRect(app.hwnd, 0, FALSE);
}

static void on_run_all() {
    if (app.m.empty()) {
        fail(L"Load a file or record first.");
        return;
    }
    if (!read_params()) return;
    if (!check_params()) return;
    SetCursor(LoadCursorW(0, IDC_WAIT));
    for (int k = 0; k < 5; ++k) run_one(k);
    SetCursor(LoadCursorW(0, IDC_ARROW));
    app.tab = TAB_COMPARE;
    layout();
    InvalidateRect(app.hwnd, 0, TRUE);
}

static void rerun_results() {
    if (app.m.empty()) return;
    bool any = false;
    for (int k = 0; k < 5; ++k) {
        if (app.has[k]) any = true;
    }
    if (!any) return;
    SetCursor(LoadCursorW(0, IDC_WAIT));
    for (int k = 0; k < 5; ++k) {
        if (app.has[k]) run_one(k);
    }
    SetCursor(LoadCursorW(0, IDC_ARROW));
    InvalidateRect(app.hwnd, 0, FALSE);
}

static void sweep_thread_proc(Vec m, Params v) {
    unsigned seed = (unsigned)std::chrono::system_clock::now().time_since_epoch().count();
    std::mt19937 rng(seed);
    SweepData d;
    d.x.resize(SWEEP_COUNT);
    for (int k = 0; k < 5; ++k) {
        d.mse[k].assign(SWEEP_COUNT, 0.0);
        d.snr[k].assign(SWEEP_COUNT, 0.0);
    }
    d.ber[0].assign(SWEEP_COUNT, 0.0);
    d.ber[1].assign(SWEEP_COUNT, 0.0);
    for (int i = 0; i < SWEEP_COUNT; ++i) {
        Params pv = v;
        pv.snr = SWEEP_SNR[i];
        d.x[i] = SWEEP_SNR[i];
        for (int k = 0; k < 5; ++k) {
            Result r = pulse::run_tech(k + 1, m, pv, rng);
            d.mse[k][i] = pulse::mse_of(m, r.rec);
            d.snr[k][i] = pulse::sqnr_of(m, r.rec);
            if (k == 3) d.ber[0][i] = r.ber;
            if (k == 4) d.ber[1][i] = r.ber;
        }
    }
    sweepPending.x.swap(d.x);
    for (int k = 0; k < 5; ++k) {
        sweepPending.mse[k].swap(d.mse[k]);
        sweepPending.snr[k].swap(d.snr[k]);
    }
    sweepPending.ber[0].swap(d.ber[0]);
    sweepPending.ber[1].swap(d.ber[1]);
    PostMessageW(app.hwnd, WM_SWEEP_DONE, 0, 0);
}

static void on_sweep() {
    if (app.m.empty()) {
        fail(L"Load a file or record first.");
        return;
    }
    if (app.sweeping) return;
    if (!read_params()) return;
    if (!check_params()) return;
    app.sweepDone = false;
    app.sweepX.clear();
    for (int k = 0; k < 5; ++k) {
        app.sweepMse[k].clear();
        app.sweepSnr[k].clear();
    }
    InvalidateRect(app.hwnd, 0, FALSE);
    app.sweeping = true;
    EnableWindow(app.btnSweep, FALSE);
    SetCursor(LoadCursorW(0, IDC_WAIT));
    Params sv = app.p;
    sv.noise = true;
    app.sweepThread = std::thread(sweep_thread_proc, app.m, sv);
}

static void on_play_original() {
    if (app.m.empty()) {
        fail(L"Load a file or record first.");
        return;
    }
    play_samples(app.m);
}

static void on_play_reconstructed(int k) {
    if (!app.has[k]) {
        fail(L"Run this technique first.");
        return;
    }
    Vec y = app.res[k].rec;
    double pk = 0;
    for (size_t i = 0; i < y.size(); ++i) {
        double a = std::fabs(y[i]);
        if (a > pk) pk = a;
    }
    if (pk > 0) {
        for (size_t i = 0; i < y.size(); ++i) y[i] = y[i] / pk * 0.95;
    }
    play_samples(y);
}

static bool write_wav(const std::wstring& path, const Vec& src) {
    Vec y = src;
    double pk = 0;
    for (size_t i = 0; i < y.size(); ++i) {
        double a = std::fabs(y[i]);
        if (a > pk) pk = a;
    }
    if (pk < 1.0) pk = 1.0;
    std::vector<short> pcm(y.size());
    for (size_t i = 0; i < y.size(); ++i) {
        double s = y[i] / pk * 32767.0;
        if (s > 32767) s = 32767;
        if (s < -32768) s = -32768;
        pcm[i] = (short)lround(s);
    }
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD dataBytes = (DWORD)(pcm.size() * 2);
    unsigned char hdr[44];
    memcpy(hdr, "RIFF", 4);
    DWORD v32 = 36 + dataBytes;
    memcpy(hdr + 4, &v32, 4);
    memcpy(hdr + 8, "WAVE", 4);
    memcpy(hdr + 12, "fmt ", 4);
    v32 = 16;
    memcpy(hdr + 16, &v32, 4);
    unsigned short v16 = 1;
    memcpy(hdr + 20, &v16, 2);
    v16 = 1;
    memcpy(hdr + 22, &v16, 2);
    v32 = FS;
    memcpy(hdr + 24, &v32, 4);
    v32 = FS * 2;
    memcpy(hdr + 28, &v32, 4);
    v16 = 2;
    memcpy(hdr + 32, &v16, 2);
    v16 = 16;
    memcpy(hdr + 34, &v16, 2);
    memcpy(hdr + 36, "data", 4);
    memcpy(hdr + 40, &dataBytes, 4);
    DWORD wrote = 0;
    bool ok = WriteFile(h, hdr, 44, &wrote, 0) && wrote == 44;
    if (ok && dataBytes > 0) ok = WriteFile(h, pcm.data(), dataBytes, &wrote, 0) && wrote == dataBytes;
    CloseHandle(h);
    return ok;
}

static void on_save(int k) {
    if (!app.has[k]) {
        fail(L"Run this technique first.");
        return;
    }
    std::wstring name = fmt(L"rec_%s.wav", TECH_NAMES[k]);
    for (size_t i = 0; i < name.size(); ++i) {
        if (name[i] >= L'A' && name[i] <= L'Z') name[i] = (wchar_t)(name[i] - L'A' + L'a');
    }
    wchar_t file[MAX_PATH];
    wcsncpy(file, name.c_str(), MAX_PATH - 1);
    file[MAX_PATH - 1] = 0;
    std::wstring ttl = fmt(L"Save %s", TECH_NAMES[k]);
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = app.hwnd;
    ofn.lpstrFilter = L"WAV file\0*.wav\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"wav";
    ofn.lpstrTitle = ttl.c_str();
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameW(&ofn)) return;
    if (!write_wav(file, app.res[k].rec)) fail(L"Could not save the file.");
}

static void on_load() {
    wchar_t file[MAX_PATH];
    file[0] = 0;
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = app.hwnd;
    ofn.lpstrFilter = L"Audio files\0*.wav;*.mp3;*.m4a;*.wma;*.aac;*.flac;*.ogg\0All files\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Choose a voice file";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return;

    Vec data;
    int rate = 0;
    bool ok = read_wav(file, data, rate);
    if (!ok) ok = decode_media(file, data, rate);
    if (!ok) {
        fail(L"Could not read the file.");
        return;
    }
    const wchar_t* nm = PathFindFileNameW(file);
    prepare_signal(data, rate, false, nm);
    InvalidateRect(app.hwnd, 0, TRUE);
}

static void on_record() {
    if (app.recording) {
        app.recStop = true;
        return;
    }
    stop_playback();
    app.recRate = 44100;
    app.recFailed = false;
    app.recData.clear();
    app.recStop = false;
    app.recording = true;
    if (app.recThread.joinable()) app.recThread.join();
    app.recThread = std::thread(record_thread_proc, app.recRate);
    SetWindowTextW(app.btnRecord, L"Stop");
}

static void finish_record() {
    if (app.recThread.joinable()) app.recThread.join();
    app.recording = false;
    SetWindowTextW(app.btnRecord, L"Record");
    if (app.recFailed) {
        fail(L"Could not start the microphone.");
        return;
    }
    if (app.recData.size() < (size_t)app.recRate) {
        fail(L"The recording is too short. Record 5 seconds or more.");
        return;
    }
    Vec data(app.recData.size());
    for (size_t i = 0; i < data.size(); ++i) data[i] = app.recData[i] / 32768.0;
    prepare_signal(data, app.recRate, true, L"");
    InvalidateRect(app.hwnd, 0, TRUE);
}

static void on_close() {
    stop_playback();
    app.recStop = true;
    if (app.recThread.joinable()) app.recThread.join();
    app.recording = false;
    if (app.sweepThread.joinable()) app.sweepThread.join();
}

static HWND make_button(HWND parent, int id, const wchar_t* text) {
    HWND h = CreateWindowExW(0, L"BUTTON", text,
                             WS_CHILD | WS_VISIBLE | BS_OWNERDRAW | WS_TABSTOP, 0, 0, 10, 10, parent,
                             (HMENU)(INT_PTR)id, app.inst, 0);
    SendMessageW(h, WM_SETFONT, (WPARAM)app.fUI, TRUE);
    return h;
}

static HWND make_edit(HWND parent, int id) {
    HWND h = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | ES_LEFT, 0, 0,
                             10, 10, parent, (HMENU)(INT_PTR)id, app.inst, 0);
    SendMessageW(h, WM_SETFONT, (WPARAM)app.fUI, TRUE);
    SendMessageW(h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(8, 6));
    return h;
}

static void draw_button(const DRAWITEMSTRUCT* dis) {
    bool down = (dis->itemState & ODS_SELECTED) != 0;
    bool disabled = (dis->itemState & ODS_DISABLED) != 0;
    bool focus = (dis->itemState & ODS_FOCUS) != 0;
    RECT r = dis->rcItem;
    COLORREF bg = disabled ? RGB(34, 34, 39) : (down ? C_BTN_DOWN : C_BTN);
    COLORREF bd = disabled ? RGB(46, 46, 53) : (focus ? C_ACCENT : C_BORDER);
    round_panel(dis->hDC, r, bg, bd, 6);
    wchar_t text[128];
    text[0] = 0;
    GetWindowTextW(dis->hwndItem, text, 128);
    RECT tr = r;
    if (down) OffsetRect(&tr, 0, 1);
    draw_text(dis->hDC, text, tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE, app.fUI,
              disabled ? RGB(110, 110, 122) : C_TEXT);
}

static void create_controls(HWND hwnd) {
    app.lblFile = CreateWindowExW(0, L"STATIC", L"No audio loaded",
                                  WS_CHILD | WS_VISIBLE | SS_LEFT | SS_ENDELLIPSIS, 0, 0, 10, 10, hwnd,
                                  (HMENU)(INT_PTR)1200, app.inst, 0);
    SendMessageW(app.lblFile, WM_SETFONT, (WPARAM)app.fSmall, TRUE);

    app.btnLoad = make_button(hwnd, ID_LOAD, L"Load file");
    app.btnRecord = make_button(hwnd, ID_RECORD, L"Record");
    app.btnDefaults = make_button(hwnd, ID_DEFAULTS, L"Defaults");
    app.btnRun = make_button(hwnd, ID_RUN, L"Run");
    app.btnRunAll = make_button(hwnd, ID_RUNALL, L"Run all five");
    app.btnPlayO = make_button(hwnd, ID_PLAYO, L"Play original");
    app.btnPlayR = make_button(hwnd, ID_PLAYR, L"Play reconstructed");
    app.btnSave = make_button(hwnd, ID_SAVE, L"Save WAV");
    app.btnSweep = make_button(hwnd, ID_SWEEP, L"Noise sweep");


    for (int i = 0; i < 10; ++i) app.edit[i] = make_edit(hwnd, ID_EDIT + i);
    apply_defaults();
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        app.hwnd = hwnd;
        create_controls(hwnd);
        layout();
        return 0;
    case WM_SIZE:
        layout();
        InvalidateRect(hwnd, 0, TRUE);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO* mm = (MINMAXINFO*)lp;
        RECT wa;
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        mm->ptMinTrackSize.x = 1120;
        mm->ptMinTrackSize.y = 640;
        mm->ptMaxTrackSize.x = wa.right - wa.left;
        mm->ptMaxTrackSize.y = wa.bottom - wa.top;
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT cr;
        GetClientRect(hwnd, &cr);
        if (cr.right > 0 && cr.bottom > 0) {
            BITMAPINFO bi;
            ZeroMemory(&bi, sizeof(bi));
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = cr.right;
            bi.bmiHeader.biHeight = -cr.bottom;
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            void* bits = 0;
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, 0, 0);
            if (!bmp) bmp = CreateCompatibleBitmap(dc, cr.right, cr.bottom);
            HGDIOBJ oldBmp = SelectObject(mem, bmp);
            paint_all(mem, cr.right, cr.bottom);
            paint_content(mem);
            BitBlt(dc, 0, 0, cr.right, cr.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, oldBmp);
            DeleteObject(bmp);
            DeleteDC(mem);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DRAWITEM: {
        const DRAWITEMSTRUCT* dis = (const DRAWITEMSTRUCT*)lp;
        draw_button(dis);
        return TRUE;
    }
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        SetBkColor(dc, C_PANEL);
        SetTextColor(dc, C_TEXT);
        return (LRESULT)app.brBg;
    }
    case WM_CTLCOLOREDIT: {
        HDC dc = (HDC)wp;
        SetBkColor(dc, C_INSET);
        SetTextColor(dc, C_TEXT);
        return (LRESULT)app.brEdit;
    }
    case WM_LBUTTONDOWN: {
        POINT pt;
        pt.x = GET_X_LPARAM(lp);
        pt.y = GET_Y_LPARAM(lp);
        for (int i = 0; i < TAB_COUNT; ++i) {
            if (PtInRect(&app.tabRect[i], pt)) {
                if (app.tab != i) {
                    app.tab = i;
                    layout();
                    InvalidateRect(hwnd, 0, TRUE);
                }
                return 0;
            }
        }
        if (PtInRect(&app.rcNoise, pt)) {
            app.noiseOn = !app.noiseOn;
            app.p.noise = app.noiseOn;
            InvalidateRect(hwnd, 0, FALSE);
            if (!app.m.empty() && read_params()) rerun_results();
            return 0;
        }
        break;
    }
    case WM_MOUSEWHEEL: {
        POINT pt;
        pt.x = GET_X_LPARAM(lp);
        pt.y = GET_Y_LPARAM(lp);
        ScreenToClient(hwnd, &pt);
        if (app.scrollMax > 0 && PtInRect(&app.rcParams, pt)) {
            int step = GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA;
            app.scrollY -= step * 64;
            if (app.scrollY < 0) app.scrollY = 0;
            if (app.scrollY > app.scrollMax) app.scrollY = app.scrollMax;
            layout();
            InvalidateRect(hwnd, 0, FALSE);
            return 0;
        }
        break;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        if (id >= ID_EDIT && id < ID_EDIT + 10) {
            int f = id - ID_EDIT;
            if (code == EN_SETFOCUS || code == EN_KILLFOCUS) {
                RECT r = app.rcEdit[f];
                InflateRect(&r, 2, 2);
                InvalidateRect(hwnd, &r, FALSE);
            }
            if (code == EN_KILLFOCUS) {
                if (f == F_SNR) {
                    if (!app.m.empty() && read_params()) rerun_results();
                }
                if (f == F_L || f == F_PW) update_p1();
                if (f == F_NB) {
                    wchar_t buf[64];
                    buf[0] = 0;
                    GetWindowTextW(app.edit[f], buf, 64);
                    double v = wcstod(buf, 0);
                    if (v >= FIELD_LO[f] && v <= FIELD_HI[f]) app.p.NB = (int)lround(v);
                }
            }
            return 0;
        }
        switch (id) {
        case ID_LOAD:
            on_load();
            return 0;
        case ID_RECORD:
            on_record();
            return 0;
        case ID_DEFAULTS:
            apply_defaults();
            InvalidateRect(hwnd, 0, TRUE);
            return 0;
        case ID_RUN:
            on_run();
            return 0;
        case ID_RUNALL:
            on_run_all();
            return 0;
        case ID_PLAYO:
            on_play_original();
            return 0;
        case ID_PLAYR:
            if (app.tab >= 1 && app.tab <= 5) on_play_reconstructed(app.tab - 1);
            return 0;
        case ID_SAVE:
            if (app.tab >= 1 && app.tab <= 5) on_save(app.tab - 1);
            return 0;
        case ID_SWEEP:
            on_sweep();
            return 0;
        }
        break;
    }
    case WM_REC_DONE:
        finish_record();
        return 0;
    case WM_SWEEP_DONE:
        if (app.sweepThread.joinable()) app.sweepThread.join();
        app.sweeping = false;
        EnableWindow(app.btnSweep, TRUE);
        app.sweepX = sweepPending.x;
        for (int k = 0; k < 5; ++k) {
            app.sweepMse[k] = sweepPending.mse[k];
            app.sweepSnr[k] = sweepPending.snr[k];
        }
        for (int k = 0; k < 2; ++k) app.sweepBer[k] = sweepPending.ber[k];
        app.sweepDone = true;
        SetCursor(LoadCursorW(0, IDC_ARROW));
        InvalidateRect(hwnd, 0, FALSE);
        return 0;
    case WM_CLOSE:
        on_close();
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

typedef BOOL(WINAPI* DpiCtxFn)(HANDLE);

static void enable_gdi_scaling() {
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (!u32) return;
    DpiCtxFn f = (DpiCtxFn)GetProcAddress(u32, "SetThreadDpiAwarenessContext");
    if (f) f((HANDLE)-4);
}

static void write_layout_check() {
    wchar_t path[MAX_PATH];
    DWORD n = GetTempPathW(MAX_PATH, path);
    if (!n) return;
    wcscat(path, L"VoicePulse-layout.txt");
    FILE* f = _wfopen(path, L"w");
    if (!f) return;
    int dpis[3] = {96, 120, 144};
    for (int i = 0; i < 3; ++i) {
        LOGFONTW lf;
        ZeroMemory(&lf, sizeof(lf));
        lf.lfHeight = -MulDiv(15, dpis[i], 72);
        lf.lfWeight = FW_NORMAL;
        lf.lfCharSet = DEFAULT_CHARSET;
        lf.lfQuality = CLEARTYPE_QUALITY;
        lf.lfPitchAndFamily = DEFAULT_PITCH | FF_DONTCARE;
        wcsncpy(lf.lfFaceName, pick_face(), LF_FACESIZE - 1);
        HFONT fnt = CreateFontIndirectW(&lf);
        HDC dc = GetDC(0);
        HGDIOBJ of = SelectObject(dc, fnt);
        TEXTMETRICW tm;
        GetTextMetricsW(dc, &tm);
        SelectObject(dc, of);
        ReleaseDC(0, dc);
        int boxH = tm.tmHeight + 10;
        int editH = boxH - 2;
        int btnH = tm.tmHeight + 24;
        int ok = (editH >= (int)tm.tmHeight && btnH >= (int)tm.tmHeight + 8) ? 1 : 0;
        fprintf(f, "scale %d dpi %d: text %d px, value box %d, edit %d, button %d, fits %d\n",
                dpis[i] * 100 / 96, dpis[i], (int)tm.tmHeight, boxH, editH, btnH, ok);
        DeleteObject(fnt);
    }
    fclose(f);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    enable_gdi_scaling();
    CoInitializeEx(0, COINIT_APARTMENTTHREADED);
    MFStartup(MF_VERSION);

    app.inst = inst;
    app.fUI = make_font(15, false);
    app.fSmall = make_font(12, false);
    app.fBold = make_font(15, true);
    app.fTick = make_font(11, false);
    app.fHdr = make_font(17, true);
    write_layout_check();
    app.brEdit = CreateSolidBrush(C_INSET);
    app.brBg = CreateSolidBrush(C_PANEL);

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(0, IDC_ARROW);
    wc.hIcon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE);
    wc.hIconSm = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, 0);
    wc.hbrBackground = 0;
    wc.lpszClassName = L"VoicePulseWindow";
    RegisterClassExW(&wc);

    RECT wa;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int maxW = wa.right - wa.left - 40;
    int maxH = wa.bottom - wa.top - 60;
    int w = 1460;
    int h = 900;
    if (w > maxW) w = maxW;
    if (h > maxH) h = maxH;
    if (w < 1120) w = maxW < 1120 ? maxW : 1120;
    if (h < 660) h = maxH < 660 ? maxH : 660;
    int x = wa.left + (wa.right - wa.left - w) / 2;
    int y = wa.top + (wa.bottom - wa.top - h) / 2;

    HWND hwnd = CreateWindowExW(0, L"VoicePulseWindow", L"Voice Pulse Modulation",
                                WS_OVERLAPPEDWINDOW, x, y, w, h, 0, 0, inst, 0);
    if (!hwnd) return 1;

    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, 0, 0, 0)) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    MFShutdown();
    CoUninitialize();
    return 0;
}
