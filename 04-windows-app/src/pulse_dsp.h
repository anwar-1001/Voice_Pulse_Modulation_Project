#pragma once

#include <vector>
#include <cmath>
#include <random>
#include <algorithm>
#include <cstddef>

namespace pulse {

typedef std::vector<double> Vec;

const double PI = 3.14159265358979323846;

inline int gcd_int(int a, int b) {
    while (b != 0) {
        int t = a % b;
        a = b;
        b = t;
    }
    return a < 0 ? -a : a;
}

inline double sinc(double x) {
    if (std::fabs(x) < 1e-12) return 1.0;
    double p = PI * x;
    return std::sin(p) / p;
}

inline double bessel_i0(double x) {
    double sum = 1.0;
    double term = 1.0;
    for (int k = 1; k < 30; ++k) {
        double r = x / (2.0 * k);
        term *= r * r;
        sum += term;
        if (term < 1e-12 * sum) break;
    }
    return sum;
}

inline Vec fir_lowpass(int order, double cut) {
    int n = order + 1;
    Vec h(n);
    double mid = order / 2.0;
    for (int i = 0; i < n; ++i) {
        double m = i - mid;
        double w = 0.54 - 0.46 * std::cos(2.0 * PI * i / order);
        h[i] = sinc(cut * m) * w;
    }
    double s = 0;
    for (int i = 0; i < n; ++i) s += h[i];
    if (s != 0) {
        for (int i = 0; i < n; ++i) h[i] /= s;
    }
    return h;
}

inline Vec fir_filter(const Vec& h, const Vec& x) {
    int L = (int)h.size();
    Vec y(x.size(), 0.0);
    for (size_t n = 0; n < x.size(); ++n) {
        int k0 = (int)n - L + 1;
        if (k0 < 0) k0 = 0;
        double acc = 0;
        for (int k = k0; k <= (int)n; ++k) acc += h[n - k] * x[k];
        y[n] = acc;
    }
    return y;
}

inline size_t mirror_index(long i, size_t n) {
    if (n == 0) return 0;
    if (n == 1) return 0;
    while (i < 0 || i >= (long)n) {
        if (i < 0) i = -i;
        if (i >= (long)n) i = 2 * (long)n - 2 - i;
    }
    return (size_t)i;
}

inline Vec filtfilt(const Vec& h, const Vec& x) {
    size_t n = x.size();
    if (n == 0) return Vec();
    int m = (int)h.size() - 1;
    int pad = 3 * m;
    Vec xp(n + 2 * (size_t)pad);
    for (int i = 0; i < pad; ++i) {
        xp[i] = 2.0 * x[0] - x[mirror_index((long)pad - i, n)];
    }
    for (size_t i = 0; i < n; ++i) xp[pad + i] = x[i];
    for (int i = 0; i < pad; ++i) {
        xp[pad + n + i] = 2.0 * x[n - 1] - x[mirror_index((long)n - 2 - i, n)];
    }
    Vec y = fir_filter(h, xp);
    std::reverse(y.begin(), y.end());
    y = fir_filter(h, y);
    std::reverse(y.begin(), y.end());
    return Vec(y.begin() + pad, y.begin() + pad + n);
}

inline Vec resample(const Vec& x, int P, int Q) {
    if (x.empty() || P <= 0 || Q <= 0) return Vec();
    int g = gcd_int(P, Q);
    P /= g;
    Q /= g;
    if (P == 1 && Q == 1) return x;

    int maxf = P > Q ? P : Q;
    int half = 10 * maxf;
    int L = 2 * half + 1;
    double fc = 1.0 / maxf;
    double beta = 5.0;
    double i0b = bessel_i0(beta);
    Vec h(L);
    for (int i = 0; i < L; ++i) {
        double t = i - half;
        double r = 2.0 * t / (L - 1);
        double arg = 1.0 - r * r;
        if (arg < 0) arg = 0;
        double w = bessel_i0(beta * std::sqrt(arg)) / i0b;
        h[i] = sinc(fc * t) * w;
    }
    double s = 0;
    for (int i = 0; i < L; ++i) s += h[i];
    if (s != 0) {
        for (int i = 0; i < L; ++i) h[i] = h[i] * P / s;
    }

    size_t n = x.size();
    int pad = half / P + 2;
    Vec xp(n + 2 * (size_t)pad);
    for (int i = 0; i < pad; ++i) xp[i] = x[mirror_index((long)pad - i, n)];
    for (size_t i = 0; i < n; ++i) xp[pad + i] = x[i];
    for (int i = 0; i < pad; ++i) xp[pad + n + i] = x[mirror_index((long)n - 2 - i, n)];

    size_t nout = (n * (size_t)P + (size_t)Q - 1) / (size_t)Q;
    Vec y(nout, 0.0);
    long shift = (long)pad * P + half;
    long last = (long)xp.size() - 1;
    for (size_t k = 0; k < nout; ++k) {
        long T = (long)k * Q + shift;
        long j1 = T / P;
        long j0 = (T - (L - 1) + P - 1) / P;
        if (j0 < 0) j0 = 0;
        if (j1 > last) j1 = last;
        double acc = 0;
        for (long j = j0; j <= j1; ++j) acc += xp[j] * h[T - j * P];
        y[k] = acc;
    }
    return y;
}

struct Params {
    int L;
    int NB;
    int R;
    int PW;
    int P0;
    int P1;
    double snr;
    double delta;
    double W0;
    double W1;
    bool noise;

    Params()
        : L(64), NB(8), R(8), PW(4), P0(2), P1(58), snr(9.0), delta(0.05), W0(0.1), W1(0.9),
          noise(true) {}
};

inline double tx_sigma(const Vec& tx, const Params& v) {
    if (!v.noise) return 0.0;
    double ps = 0;
    for (size_t i = 0; i < tx.size(); ++i) ps += tx[i] * tx[i];
    if (!tx.empty()) ps /= (double)tx.size();
    return std::sqrt(ps) * std::pow(10.0, -v.snr / 20.0);
}

inline void add_noise(Vec& s, double sigma, std::mt19937& rng) {
    if (sigma <= 0) return;
    std::normal_distribution<double> nd(0.0, 1.0);
    for (size_t i = 0; i < s.size(); ++i) s[i] += sigma * nd(rng);
}

inline Vec pam_tx(const Vec& m, int L) {
    Vec w(m.size() * (size_t)L, 0.0);
    int half = L / 2;
    for (size_t i = 0; i < m.size(); ++i) {
        double a = (m[i] + 1.0) / 2.0;
        size_t base = i * (size_t)L;
        for (int k = 0; k < half; ++k) w[base + k] = a;
    }
    return w;
}

inline Vec pam_rx(const Vec& r, int L) {
    size_t nb = r.size() / (size_t)L;
    Vec y(nb, 0.0);
    int k0 = 4;
    int k1 = L / 2 - 5;
    int cnt = k1 - k0 + 1;
    if (cnt < 1) return Vec(nb, 0.0);
    for (size_t i = 0; i < nb; ++i) {
        const double* b = &r[i * (size_t)L];
        double s = 0;
        for (int k = k0; k <= k1; ++k) s += b[k];
        y[i] = 2.0 * (s / cnt) - 1.0;
    }
    return y;
}

inline Vec pwm_tx(const Vec& m, int L, double W0, double W1) {
    Vec w(m.size() * (size_t)L, 0.0);
    for (size_t i = 0; i < m.size(); ++i) {
        double a = (m[i] + 1.0) / 2.0;
        long wd = std::lround((W0 + (W1 - W0) * a) * L);
        if (wd < 0) wd = 0;
        if (wd > L) wd = L;
        size_t base = i * (size_t)L;
        for (long k = 0; k < wd; ++k) w[base + k] = 1.0;
    }
    return w;
}

inline Vec pwm_rx(const Vec& r, int L, double W0, double W1) {
    size_t nb = r.size() / (size_t)L;
    Vec y(nb, 0.0);
    double span = W1 - W0;
    if (span == 0) return y;
    for (size_t i = 0; i < nb; ++i) {
        const double* b = &r[i * (size_t)L];
        int on = 0;
        for (int k = 0; k < L; ++k) {
            if (b[k] > 0.5) ++on;
        }
        double wd = (double)on / L;
        double v = 2.0 * (wd - W0) / span - 1.0;
        if (v < -1) v = -1;
        if (v > 1) v = 1;
        y[i] = v;
    }
    return y;
}

inline Vec ppm_tx(const Vec& m, int L, int PW, int P0, int P1) {
    Vec w(m.size() * (size_t)L, 0.0);
    for (size_t i = 0; i < m.size(); ++i) {
        double a = (m[i] + 1.0) / 2.0;
        long pos = std::lround(P0 + (P1 - P0) * a);
        size_t base = i * (size_t)L;
        for (int k = 0; k < PW; ++k) {
            long idx = pos + k;
            if (idx >= 0 && idx < L) w[base + idx] = 1.0;
        }
    }
    return w;
}

inline Vec ppm_rx(const Vec& r, int L, int PW, int P0, int P1) {
    size_t nb = r.size() / (size_t)L;
    Vec y(nb, 0.0);
    double span = (double)(P1 - P0);
    if (span == 0 || PW < 1 || PW > L) return y;
    for (size_t i = 0; i < nb; ++i) {
        const double* b = &r[i * (size_t)L];
        double cur = 0;
        for (int k = 0; k < PW; ++k) cur += b[k];
        double best = cur;
        int bestpos = 0;
        for (int p = 1; p + PW <= L; ++p) {
            cur += b[p + PW - 1] - b[p - 1];
            if (cur > best) {
                best = cur;
                bestpos = p;
            }
        }
        double v = 2.0 * (bestpos - P0) / span - 1.0;
        if (v < -1) v = -1;
        if (v > 1) v = 1;
        y[i] = v;
    }
    return y;
}

inline Vec pcm_tx(const Vec& m, int NB, int L, Vec& bits) {
    int levels = 1 << NB;
    size_t n = m.size();
    int spb = L / NB;
    bits.assign(n * (size_t)NB, 0.0);
    Vec w(n * (size_t)L, 0.0);
    for (size_t i = 0; i < n; ++i) {
        double a = (m[i] + 1.0) / 2.0;
        long q = (long)std::floor(a * levels);
        if (q < 0) q = 0;
        if (q > levels - 1) q = levels - 1;
        size_t base = i * (size_t)L;
        for (int b = 0; b < NB; ++b) {
            int bit = (int)((q >> (NB - 1 - b)) & 1);
            bits[i * NB + b] = (double)bit;
            size_t off = base + (size_t)b * spb;
            for (int k = 0; k < spb; ++k) w[off + k] = (double)bit;
        }
    }
    return w;
}

inline Vec pcm_detect(const Vec& r, int spb) {
    if (spb < 1) return Vec();
    size_t nb = r.size() / (size_t)spb;
    Vec b(nb, 0.0);
    for (size_t i = 0; i < nb; ++i) {
        const double* p = &r[i * (size_t)spb];
        double s = 0;
        for (int k = 0; k < spb; ++k) s += p[k];
        b[i] = (s / spb > 0.5) ? 1.0 : 0.0;
    }
    return b;
}

inline Vec pcm_decode(const Vec& bits, int NB) {
    size_t n = bits.size() / (size_t)NB;
    Vec y(n, 0.0);
    double levels = (double)(1 << NB);
    for (size_t i = 0; i < n; ++i) {
        long q = 0;
        for (int b = 0; b < NB; ++b) {
            q = (q << 1) | (bits[i * NB + b] > 0.5 ? 1 : 0);
        }
        y[i] = (q + 0.5) / levels * 2.0 - 1.0;
    }
    return y;
}

inline Vec dm_tx(const Vec& mi, double delta, int spb, Vec& bits) {
    size_t n = mi.size();
    bits.assign(n, 0.0);
    double yq = 0;
    for (size_t i = 0; i < n; ++i) {
        if (mi[i] >= yq) {
            bits[i] = 1.0;
            yq += delta;
        } else {
            yq -= delta;
        }
    }
    Vec w(n * (size_t)spb, 0.0);
    for (size_t i = 0; i < n; ++i) {
        size_t base = i * (size_t)spb;
        for (int k = 0; k < spb; ++k) w[base + k] = bits[i];
    }
    return w;
}

inline Vec dm_rx(const Vec& bits, double delta, int R, int Fs) {
    size_t n = bits.size();
    if (n == 0 || R < 1) return Vec();
    Vec s(n, 0.0);
    double acc = 0;
    for (size_t i = 0; i < n; ++i) {
        acc += (bits[i] > 0.5 ? 1.0 : -1.0) * delta;
        s[i] = acc;
    }
    double cut = 3400.0 / (Fs * R / 2.0);
    if (cut >= 1) cut = 0.99;
    Vec h = fir_lowpass(100, cut);
    int d = 50;
    size_t total = n + (size_t)d;
    Vec padded(total, 0.0);
    for (size_t i = 0; i < n; ++i) padded[i] = s[i];
    Vec f = fir_filter(h, padded);
    Vec y;
    y.reserve(n / (size_t)R + 1);
    for (size_t i = (size_t)d; i < total; i += (size_t)R) y.push_back(f[i]);
    return y;
}

inline double mse_of(const Vec& a, const Vec& b) {
    size_t n = a.size() < b.size() ? a.size() : b.size();
    if (n == 0) return 0;
    double s = 0;
    for (size_t i = 0; i < n; ++i) {
        double d = a[i] - b[i];
        s += d * d;
    }
    return s / n;
}

inline double sqnr_of(const Vec& a, const Vec& b) {
    size_t n = a.size() < b.size() ? a.size() : b.size();
    if (n == 0) return 0;
    double sa = 0, sd = 0;
    for (size_t i = 0; i < n; ++i) {
        sa += a[i] * a[i];
        double d = a[i] - b[i];
        sd += d * d;
    }
    if (sd == 0) return 300.0;
    if (sa == 0) return -300.0;
    return 10.0 * std::log10(sa / sd);
}

inline double ber_of(const Vec& a, const Vec& b) {
    size_t n = a.size() < b.size() ? a.size() : b.size();
    if (n == 0) return 0;
    size_t bad = 0;
    for (size_t i = 0; i < n; ++i) {
        if ((a[i] > 0.5) != (b[i] > 0.5)) ++bad;
    }
    return (double)bad / n;
}

inline Vec slice(const Vec& a, size_t n) {
    if (a.size() <= n) return a;
    return Vec(a.begin(), a.begin() + (long)n);
}

enum {
    PREP_OK = 0,
    PREP_EMPTY = 1,
    PREP_SHORT = 2,
    PREP_SILENT = 3
};

inline int prepare_signal(const Vec& in, int fs0, Vec& out, double& scale) {
    if (in.empty()) return PREP_EMPTY;
    if (in.size() < 1000) return PREP_SHORT;
    if (fs0 <= 0) return PREP_EMPTY;
    double cut = 3400.0 / (fs0 / 2.0);
    if (cut >= 1.0) cut = 0.99;
    Vec h = fir_lowpass(254, cut);
    Vec xf = filtfilt(h, in);
    Vec mm = resample(xf, 8000, fs0);
    if (mm.empty()) return PREP_EMPTY;
    double sc = 0;
    for (size_t i = 0; i < mm.size(); ++i) {
        double a = std::fabs(mm[i]);
        if (a > sc) sc = a;
    }
    if (!(sc > 0)) return PREP_SILENT;
    out.resize(mm.size());
    for (size_t i = 0; i < mm.size(); ++i) out[i] = mm[i] / sc;
    scale = sc;
    return PREP_OK;
}

struct Result {
    Vec tx;
    Vec rx;
    Vec rec;
    Vec recq;
    double ber;
    double rate;
    Result() : ber(-1.0), rate(-1.0) {}
};

inline Result run_tech(int k, const Vec& m, const Params& v, std::mt19937& rng) {
    Result res;
    int L = v.L;
    size_t N = m.size();

    if (k == 1) {
        res.tx = pam_tx(m, L);
        res.rx = res.tx;
        add_noise(res.rx, tx_sigma(res.tx, v), rng);
        res.rec = pam_rx(res.rx, L);
        res.recq = pam_rx(res.tx, L);
    } else if (k == 2) {
        res.tx = pwm_tx(m, L, v.W0, v.W1);
        res.rx = res.tx;
        add_noise(res.rx, tx_sigma(res.tx, v), rng);
        res.rec = pwm_rx(res.rx, L, v.W0, v.W1);
        res.recq = pwm_rx(res.tx, L, v.W0, v.W1);
    } else if (k == 3) {
        res.tx = ppm_tx(m, L, v.PW, v.P0, v.P1);
        res.rx = res.tx;
        add_noise(res.rx, tx_sigma(res.tx, v), rng);
        res.rec = ppm_rx(res.rx, L, v.PW, v.P0, v.P1);
        res.recq = ppm_rx(res.tx, L, v.PW, v.P0, v.P1);
    } else if (k == 4) {
        Vec bits;
        res.tx = pcm_tx(m, v.NB, L, bits);
        res.rx = res.tx;
        add_noise(res.rx, tx_sigma(res.tx, v), rng);
        Vec rb = pcm_detect(res.rx, L / v.NB);
        res.rec = pcm_decode(rb, v.NB);
        res.recq = pcm_decode(bits, v.NB);
        res.ber = ber_of(rb, bits);
        res.rate = 8000.0 * v.NB / 1000.0;
    } else {
        Vec mi = resample(m, v.R, 1);
        Vec bits;
        res.tx = dm_tx(mi, v.delta, L / v.R, bits);
        res.rx = res.tx;
        add_noise(res.rx, tx_sigma(res.tx, v), rng);
        Vec rb = pcm_detect(res.rx, L / v.R);
        Vec yy = dm_rx(rb, v.delta, v.R, 8000);
        res.rec = slice(yy, N);
        yy = dm_rx(bits, v.delta, v.R, 8000);
        res.recq = slice(yy, N);
        res.ber = ber_of(rb, bits);
        res.rate = 8000.0 * v.R / 1000.0;
    }
    return res;
}

}
