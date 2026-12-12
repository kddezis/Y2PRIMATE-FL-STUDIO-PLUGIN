#include "Analyzer.h"
#include <cmath>
#include <vector>
#include <algorithm>

namespace
{
    // Lee un trozo (hasta maxSeconds) en mono y lo reduce a ~11 kHz
    std::vector<float> loadMono (const juce::File& file, double& effSr, double maxSeconds)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (file));
        if (r == nullptr || r->sampleRate <= 0.0) return {};

        const double sr = r->sampleRate;
        const int decim = juce::jmax (1, (int) std::lround (sr / 11025.0));
        effSr = sr / decim;

        const juce::int64 total = r->lengthInSamples;
        const double durSec = (double) total / sr;
        const juce::int64 start = (juce::int64) (juce::jmin (20.0, durSec * 0.15) * sr); // salta la intro
        const juce::int64 count = juce::jmin (total - start, (juce::int64) (maxSeconds * sr));
        if (count <= 0) return {};

        std::vector<float> out;
        out.reserve ((size_t) (count / decim) + 1);

        const int chunk = 1 << 15;
        juce::AudioBuffer<float> buf ((int) r->numChannels, chunk);
        juce::int64 pos = start;
        float acc = 0.0f;
        int accN = 0;

        while (pos < start + count)
        {
            const int n = (int) juce::jmin ((juce::int64) chunk, start + count - pos);
            buf.clear();
            if (! r->read (&buf, 0, n, pos, true, true)) break;
            const int chs = buf.getNumChannels();
            for (int i = 0; i < n; ++i)
            {
                float s = 0.0f;
                for (int c = 0; c < chs; ++c) s += buf.getSample (c, i);
                acc += s / (float) chs;
                if (++accN == decim) { out.push_back (acc / (float) decim); acc = 0.0f; accN = 0; }
            }
            pos += n;
        }
        return out;
    }

    // ---------------- BPM ----------------
    double estimateBpm (const std::vector<float>& x, double sr)
    {
        constexpr int order = 10, N = 1 << order, hop = 64;
        if ((int) x.size() < N * 8) return 0.0;

        juce::dsp::FFT fft (order);
        juce::dsp::WindowingFunction<float> window ((size_t) N, juce::dsp::WindowingFunction<float>::hann);
        std::vector<float> buf ((size_t) N * 2), prev ((size_t) N / 2, 0.0f), env;
        const int frames = ((int) x.size() - N) / hop;
        env.reserve ((size_t) frames);

        for (int f = 0; f < frames; ++f)
        {
            std::fill (buf.begin(), buf.end(), 0.0f);
            std::copy (x.begin() + (size_t) f * hop, x.begin() + (size_t) f * hop + N, buf.begin());
            window.multiplyWithWindowingTable (buf.data(), (size_t) N);
            fft.performFrequencyOnlyForwardTransform (buf.data());

            float flux = 0.0f;
            for (int k = 1; k < N / 2; ++k)
            {
                const float m = std::log1p (buf[(size_t) k]);
                flux += juce::jmax (0.0f, m - prev[(size_t) k]);
                prev[(size_t) k] = m;
            }
            env.push_back (flux);
        }

        const int M = (int) env.size();
        double mean = 0.0;
        for (auto v : env) mean += v;
        mean /= (double) M;
        for (auto& v : env) v = (float) (v - mean);

        const double fps = sr / hop;
        const int lagMin = juce::jmax (2, (int) std::floor (fps * 60.0 / 185.0));
        const int lagMax = (int) std::ceil (fps * 60.0 / 68.0);
        const int acMax  = juce::jmin (lagMax * 2 + 3, M / 2);
        if (acMax <= lagMax + 1) return 0.0;

        std::vector<double> ac ((size_t) acMax + 1, 0.0);
        for (int lag = 1; lag <= acMax; ++lag)
        {
            double s = 0.0;
            for (int i = 0; i + lag < M; ++i) s += (double) env[(size_t) i] * (double) env[(size_t) (i + lag)];
            ac[(size_t) lag] = s / (double) (M - lag);
        }

        auto score = [&] (int l)
        {
            double s = ac[(size_t) l];
            if (2 * l <= acMax) s += 0.5 * ac[(size_t) (2 * l)];
            return s;
        };

        int bestLag = 0;
        double best = -1e300;
        for (int l = lagMin; l <= lagMax && l + 1 <= acMax; ++l)
        {
            const double bpm = 60.0 * fps / l;
            const double z = std::log2 (bpm / 135.0) / 0.7;   // preferencia suave por 100-170 BPM
            const double prior = std::exp (-0.5 * z * z);
            const double v = score (l) * prior;
            if (v > best) { best = v; bestLag = l; }
        }
        if (bestLag <= 1) return 0.0;

        // interpolacion parabolica para afinar
        double delta = 0.0;
        const double a = score (bestLag - 1), b = score (bestLag), c = score (bestLag + 1);
        const double den = a - 2.0 * b + c;
        if (std::abs (den) > 1e-12) delta = juce::jlimit (-1.0, 1.0, 0.5 * (a - c) / den);

        double bpm = 60.0 * fps / ((double) bestLag + delta);
        while (bpm < 70.0)  bpm *= 2.0;
        while (bpm > 180.0) bpm /= 2.0;
        return bpm;
    }

    // ---------------- KEY ----------------
    void estimateKey (const std::vector<float>& x, double sr, int& tonic, bool& minor)
    {
        constexpr int order = 13, N = 1 << order, hop = N / 2;
        tonic = 0; minor = false;
        if ((int) x.size() < N * 2) return;

        juce::dsp::FFT fft (order);
        juce::dsp::WindowingFunction<float> window ((size_t) N, juce::dsp::WindowingFunction<float>::hann);
        std::vector<float> buf ((size_t) N * 2);

        const double binHz = sr / N;
        const int kLo = (int) std::ceil (65.0 / binHz);
        const int kHi = juce::jmin (N / 2 - 1, (int) std::floor (2000.0 / binHz));
        std::vector<int> pcOf ((size_t) N / 2, 0);
        for (int k = kLo; k <= kHi; ++k)
        {
            const double midi = 69.0 + 12.0 * std::log2 ((k * binHz) / 440.0);
            pcOf[(size_t) k] = (((int) std::lround (midi)) % 12 + 12) % 12;
        }

        double chroma[12] = {};
        const int frames = ((int) x.size() - N) / hop + 1;
        for (int f = 0; f < frames; ++f)
        {
            std::fill (buf.begin(), buf.end(), 0.0f);
            std::copy (x.begin() + (size_t) f * hop, x.begin() + (size_t) f * hop + N, buf.begin());
            window.multiplyWithWindowingTable (buf.data(), (size_t) N);
            fft.performFrequencyOnlyForwardTransform (buf.data());
            for (int k = kLo; k <= kHi; ++k)
                chroma[pcOf[(size_t) k]] += std::sqrt ((double) buf[(size_t) k]);
        }

        // perfiles Krumhansl-Kessler
        static const double maj[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double min[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

        auto corr = [&] (const double* prof, int t)
        {
            double mc = 0, mp = 0;
            for (int i = 0; i < 12; ++i) { mc += chroma[i]; mp += prof[i]; }
            mc /= 12; mp /= 12;
            double num = 0, dc = 0, dp = 0;
            for (int i = 0; i < 12; ++i)
            {
                const double c = chroma[(i + t) % 12] - mc;   // nota i de la escala empezando en t
                const double p = prof[i] - mp;
                num += c * p; dc += c * c; dp += p * p;
            }
            return num / (std::sqrt (dc * dp) + 1e-12);
        };

        double best = -2.0;
        for (int t = 0; t < 12; ++t)
        {
            const double cM = corr (maj, t), cm = corr (min, t);
            if (cM > best) { best = cM; tonic = t; minor = false; }
            if (cm > best) { best = cm; tonic = t; minor = true; }
        }
    }
}

AnalysisResult analyseTrack (const juce::File& file)
{
    AnalysisResult res;
    double sr = 0.0;
    auto x = loadMono (file, sr, 100.0);
    if (sr <= 0.0 || (double) x.size() < sr * 8.0) return res;

    res.bpm = estimateBpm (x, sr);

    int tonic = 0; bool minor = false;
    estimateKey (x, sr, tonic, minor);

    static const char* majNames[12] = { "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    static const char* minNames[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B" };
    static const int majCam[12] = { 8, 3, 10, 5, 12, 7, 2, 9, 4, 11, 6, 1 };
    static const int minCam[12] = { 5, 12, 7, 2, 9, 4, 11, 6, 1, 8, 3, 10 };

    res.key     = juce::String (minor ? minNames[tonic] : majNames[tonic]) + (minor ? " minor" : " major");
    res.camelot = juce::String (minor ? minCam[tonic] : majCam[tonic]) + (minor ? "A" : "B");
    res.ok = res.bpm > 0.0;
    return res;
}
