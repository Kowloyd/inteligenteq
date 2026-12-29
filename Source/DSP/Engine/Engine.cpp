#include "Engine.h"
#include <chrono>

namespace rh
{
void Engine::prepare (double sr, int maxBlock, int channels, ParamSource src, bool synchronous)
{
    stop();
    fs = sr;
    maxN = std::max (16, maxBlock);
    numChannels = std::clamp (channels, 1, 2);
    sync = synchronous;
    source = std::move (src);
    for (auto* set : { &raw, &dry, &pre, &wet })
        for (auto& v : *set)
            v.assign ((size_t)maxN, 0.0);
    fifo.prepare ((int)std::max (sr, maxN * 4.0)); // about one second of headroom
    conditioner.prepare (sr);
    monitor.prepare (sr);
    transparency.prepare (sr);
    filters.prepare (sr, numChannels);
    stereo.prepare (sr);
    for (auto& m : inMeter)
        m.prepare (sr);
    for (auto& m : outMeter)
        m.prepare (sr);
    analysis.prepare (sr, numChannels);
    smooth = onePole (1.0 / sr, 0.008);
    reset();
    if (! sync)
    {
        running = true;
        worker = std::thread ([this] { run(); });
    }
}

void Engine::reset()
{
    conditioner.reset();
    monitor.reset();
    transparency.reset();
    loudness.reset();
    filters.reset();
    stereo.reset();
    ctlPos = 0;
    segIn = segOut = segL = segR = segX = 0;
    segN = 0;
    makeup = 1;
    wetFade = 1;
    first = true;
}

void Engine::stop()
{
    running = false;
    if (worker.joinable())
        worker.join();
}

void Engine::run()
{
    using Clock = std::chrono::steady_clock;
    auto last = Clock::now();
    double busy = 0;
    while (running.load (std::memory_order_relaxed))
    {
        const auto t0 = Clock::now();
        source (analysisParams);
        const int n = analysis.pump (fifo, analysisParams);
        const auto t1 = Clock::now();
        if (n > 0)
            busy += std::chrono::duration<double> (t1 - t0).count();
        if (const double span = std::chrono::duration<double> (t1 - last).count(); span > 1.0)
        {
            analysisLoad = (float)(busy / span);
            busy = 0;
            last = t1;
        }
        std::this_thread::sleep_for (std::chrono::milliseconds (3));
    }
}

void Engine::process (double* const* ch, int numCh, int n, const EngineParams& p) noexcept
{
    const auto t0 = std::chrono::steady_clock::now();
    numCh = std::min (numCh, numChannels);
    for (int done = 0; done < n;)
    {
        const int len = std::min (n - done, maxN);
        double* c[2]{ ch[0] + done, numCh > 1 ? ch[1] + done : nullptr };
        processChunk (c, numCh, len, p);
        done += len;
        if (sync)
            analysis.pump (fifo, p);
    }
    const double dt = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), dur = n / fs;
    if (n > 0)
        audioLoad.store ((float)lerp (audioLoad.load (std::memory_order_relaxed), dt / dur, onePole (dur, 0.5)), std::memory_order_relaxed);
}

void Engine::processChunk (double* const* ch, int numCh, int n, const EngineParams& p) noexcept
{
    const auto N = (size_t)numCh;
    for (size_t c = 0; c < N; ++c)
        std::copy (ch[c], ch[c] + n, raw[c].begin());
    conditioner.process (ch, numCh, n, p.inputGainDb, p.dcBlock);
    for (size_t c = 0; c < N; ++c)
    {
        std::copy (ch[c], ch[c] + n, dry[c].begin());
        std::copy (ch[c], ch[c] + n, wet[c].begin());
        inMeter[c].process (ch[c], n);
    }
    analysis.targets.update();

    if (first)
    {
        activeStereo = p.stereoMode;
        mix = p.mix;
        outGain = dbToGain (p.outputGainDb);
        bypassMix = p.bypass ? 1 : 0;
        first = false;
    }
    // A change of the M/S domain is made while the wet path is faded out.
    const bool wantMS = p.stereoMode == StereoMode::MidSide, isMS = activeStereo == StereoMode::MidSide;
    if (wantMS == isMS)
        activeStereo = p.stereoMode;
    else if (wetFade < 1e-4)
    {
        activeStereo = p.stereoMode;
        filters.reset();
        ctlPos = 0;
    }
    const bool fadeOut = wantMS != isMS && activeStereo != p.stereoMode;
    const bool ms = numCh == 2 && activeStereo == StereoMode::MidSide;

    if (ms)
        for (int i = 0; i < n; ++i)
            StereoEngine::encodeMS (wet[0][(size_t)i], wet[1][(size_t)i]);
    for (size_t c = 0; c < N; ++c)
        std::copy (wet[c].begin(), wet[c].begin() + n, pre[c].begin());

    const int ctl = filters.controlInterval();
    const double ctlDt = ctl / fs;
    const double outT = dbToGain (p.outputGainDb), bypT = p.bypass ? 1.0 : 0.0, fadeT = fadeOut ? 0.0 : 1.0;
    for (int pos = 0; pos < n;)
    {
        if (ctlPos == 0)
        {
            const double inv = 1.0 / std::max (1, segN);
            transparency.detectTransient (segIn * inv, ctlDt, p.transientProtection);
            if (numCh == 2)
                stereo.measure (segL * inv, segR * inv, segX * inv, ctlDt);
            makeup = loudness.update (segIn * inv, segOut * inv, ctlDt, p.loudnessComp);
            segIn = segOut = segL = segR = segX = 0;
            segN = 0;
            filters.controlUpdate (p, analysis.targets.read(), transparency, stereo, numCh);
        }
        const int len = std::min (n - pos, ctl - ctlPos);
        double* w[2]{ wet[0].data() + pos, wet[1].data() + pos };
        filters.process (w, numCh, len);

        for (int i = pos; i < pos + len; ++i)
        {
            const auto k = (size_t)i;
            double y[2]{ wet[0][k], numCh > 1 ? wet[1][k] : 0.0 };
            if (ms)
                StereoEngine::decodeMS (y[0], y[1]);
            wetFade += (fadeT - wetFade) * smooth;
            mix += (p.mix - mix) * smooth;
            outGain += (outT - outGain) * smooth;
            bypassMix += (bypT - bypassMix) * smooth;
            if (std::abs (bypT - bypassMix) < 1e-7)
                bypassMix = bypT;
            if (std::abs (fadeT - wetFade) < 1e-7)
                wetFade = fadeT;
            if (std::abs (p.mix - mix) < 1e-7)
                mix = p.mix;
            monitor.beginSample (p.monitor, p.deltaGainDb);
            const double m = mix * wetFade;
            for (size_t c = 0; c < N; ++c)
            {
                const double d = dry[c][k], processed = (d + (y[c] - d) * m) * makeup, fin = processed * outGain;
                segIn += d * d;
                segOut += (d + (y[c] - d) * m) * (d + (y[c] - d) * m);
                double o = monitor.select (d, y[c], processed, fin, m);
                if (bypassMix >= 1)
                    o = raw[c][k];
                else if (bypassMix > 0)
                    o += (raw[c][k] - o) * bypassMix;
                ch[c][i] = o;
            }
            if (numCh == 2)
            {
                segL += dry[0][k] * dry[0][k];
                segR += dry[1][k] * dry[1][k];
                segX += dry[0][k] * dry[1][k];
            }
        }
        segN += len;
        pos += len;
        ctlPos = (ctlPos + len) % ctl;
    }
    makeupDb.store ((float)gainToDb (makeup), std::memory_order_relaxed);
    for (size_t c = 0; c < N; ++c)
        outMeter[c].process (ch[c], n);

    fifo.push (n,
               [this, numCh] (int i, float* f) noexcept
               {
                   const auto k = (size_t)i;
                   f[0] = (float)pre[0][k];
                   f[1] = numCh > 1 ? (float)pre[1][k] : 0.0f;
                   f[2] = (float)wet[0][k];
                   f[3] = numCh > 1 ? (float)wet[1][k] : 0.0f;
               });
}
}
