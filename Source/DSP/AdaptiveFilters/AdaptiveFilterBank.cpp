#include "AdaptiveFilterBank.h"

namespace rh
{
void AdaptiveFilterBank::prepare (double sr, int)
{
    fs = sr;
    ctl = 16 * std::max (1, (int)std::lround (sr / 48000.0));
    dt = ctl / fs;
    reset();
}

void AdaptiveFilterBank::reset()
{
    for (auto& s : slots)
        s = {};
    for (auto& m : meters)
    {
        m.red = 0;
        m.red2 = 0;
        m.owner = 0;
    }
    totalReduction = 0;
    counter = 0;
}

void AdaptiveFilterBank::controlUpdate (const EngineParams& p, const SlotTargets& targets, TransparencyEngine& transparency,
                                        const StereoEngine& stereo, int numCh) noexcept
{
    std::array<std::array<TransparencyEngine::Request, kMaxFilters>, 2> req{};
    std::array<double, kMaxFilters> attack{}, release{};
    const double glide = onePole (dt, 0.012);

    for (size_t i = 0; i < kMaxFilters; ++i)
    {
        auto& s = slots[i];
        const auto& u = p.filters[i];
        const auto& t = targets[i];
        const bool user = u.on, automatic = ! user && p.mode == OperatingMode::Automatic && t.source != 0;
        const bool enabled = (user && ! u.bypass) || automatic;
        const uint32_t key = user ? 0xffffffffu : automatic ? t.source : 0u;

        double freq = 1000, q = 8, depth = 0, thr = 0;
        ChannelTarget target = ChannelTarget::Both;
        bool dyn = false;
        if (user)
        {
            const bool follow = (u.tracking || u.mode == FilterMode::Tracking) && ! u.locked && t.followFreq > 0;
            freq = follow ? t.followFreq : u.freq;
            q = u.q;
            depth = u.reduction;
            thr = u.threshold;
            target = u.channel;
            dyn = u.mode != FilterMode::Static;
            attack[i] = dyn ? u.attackMs * 0.001 : 0.015;
            release[i] = dyn ? u.releaseMs * 0.001 : 0.015;
        }
        else if (automatic)
        {
            freq = t.freq;
            q = t.q;
            depth = std::min (t.reduction, p.maxReductionDb);
            thr = t.threshold;
            target = t.channel;
            dyn = true;
            attack[i] = p.autoAttackMs * 0.001;
            release[i] = p.autoReleaseMs * 0.001;
        }

        const double red = std::max (s.ch[0].red, s.ch[1].red);
        bool allow = enabled;
        if (key != s.key)
        {
            if (red < 0.03)
            {
                s.key = key;
                s.logF = std::log2 (std::clamp (freq, kMinFreq, kMaxFreq));
                s.q = q;
                for (auto& c : s.ch)
                {
                    c.det.reset();
                    c.power = 0;
                }
            }
            else
            {
                allow = false;
                release[i] = 0.02;
            } // fade out before jumping
        }
        else if (enabled || red > 0.03)
        {
            if (enabled)
            {
                s.logF += (std::log2 (std::clamp (freq, kMinFreq, kMaxFreq)) - s.logF) * glide;
                s.q *= std::pow (q / s.q, glide);
            }
        }
        if (! enabled)
            release[i] = 0.02;
        s.dynamic = dyn && enabled;

        if (s.logF != s.lastLogF)
        {
            s.lastG = BellCoefs::warp (std::exp2 (s.logF), fs);
            s.lastLogF = s.logF;
        }
        if (s.dynamic)
        {
            s.detG = s.lastG;
            s.detK = 1.0 / std::max (s.q * 0.7, 1.0);
        }

        std::array<double, 2> want{};
        for (size_t c = 0; c < (size_t)numCh; ++c)
        {
            if (allow && (target == ChannelTarget::Both || (int)c == (int)target - 1 || numCh == 1))
            {
                want[c] = depth;
                if (dyn)
                {
                    const double level = powToDb (s.ch[c].power);
                    want[c] = std::clamp (level - thr, 0.0, depth);
                }
            }
        }
        if (numCh == 2 && dyn && target == ChannelTarget::Both)
            StereoEngine::link (want[0], want[1], stereo.linkAmount (p), p);
        for (size_t c = 0; c < 2; ++c)
            req[c][i] = { s.logF, s.q, want[c], user };
        meters[i].owner.store (user ? 2 : automatic ? 1 : 0, std::memory_order_relaxed);
    }

    double total = 0;
    for (size_t c = 0; c < (size_t)numCh; ++c)
    {
        transparency.apply (req[c], p);
        double sum = 0, autoSum = 0;
        for (size_t i = 0; i < kMaxFilters; ++i)
        {
            auto& ch = slots[i].ch[c];
            const double want = req[c][i].red;
            ch.red += (want - ch.red) * onePole (dt, want > ch.red ? attack[i] : std::max (release[i], 0.0005));
            if (ch.red < 1e-3 && want < 1e-3)
                ch.red = 0;
            if (! req[c][i].user)
                autoSum += ch.red;
        }
        // Slow releases overlapping fast attacks must not exceed the budget either.
        const double over = autoSum > transparency.automaticBudget() ? transparency.automaticBudget() / autoSum : 1.0;
        for (size_t i = 0; i < kMaxFilters; ++i)
        {
            auto& s = slots[i];
            auto& ch = s.ch[c];
            if (! req[c][i].user)
                ch.red *= over;
            sum += ch.red;
            if (ch.red == 0 && std::abs (ch.c.m) < 1e-9)
            {
                ch.c.m = 0;
                ch.step = { 0, 0, 0 };
                ch.bell.reset();
                ch.det.sanitise();
                continue;
            }
            const auto next = BellCoefs::make (s.lastG, std::clamp (s.q, 1.0, 100.0), ch.red);
            if (ch.c.m == 0)
            {
                ch.c.g = next.g;
                ch.c.k = next.k;
            } // nothing audible yet: no glide needed
            const double inv = 1.0 / ctl;
            ch.step = { (next.g - ch.c.g) * inv, (next.k - ch.c.k) * inv, (next.m - ch.c.m) * inv };
            ch.bell.sanitise();
            ch.det.sanitise();
        }
        total = std::max (total, sum);
    }
    for (size_t i = 0; i < kMaxFilters; ++i)
    {
        auto& s = slots[i];
        auto& m = meters[i];
        s.sounding = false;
        for (size_t c = 0; c < (size_t)numCh; ++c)
            s.sounding = s.sounding || s.ch[c].red > 0 || s.ch[c].c.m != 0;
        m.freq.store ((float)std::exp2 (s.logF), std::memory_order_relaxed);
        m.q.store ((float)s.q, std::memory_order_relaxed);
        m.red.store ((float)s.ch[0].red, std::memory_order_relaxed);
        m.red2.store ((float)s.ch[numCh > 1 ? 1 : 0].red, std::memory_order_relaxed);
    }
    totalReduction.store ((float)total, std::memory_order_relaxed);
}

void AdaptiveFilterBank::process (double* const* chans, int numCh, int n) noexcept
{
    // All sidechains listen to the unfiltered input, so detection does not depend on filter order.
    for (auto& s : slots)
    {
        if (! s.dynamic)
            continue;
        const double tau = std::clamp (1.2 / std::exp2 (s.logF), 0.0015, 0.03), a = onePole (1.0 / fs, tau);
        for (int c = 0; c < numCh; ++c)
        {
            auto& ch = s.ch[(size_t)c];
            const double* x = chans[c];
            double p = ch.power;
            for (int i = 0; i < n; ++i)
            {
                const double b = ch.det.band (x[i], s.detG, s.detK) * s.detK;
                p += (2 * b * b - p) * a;
            }
            ch.power = p;
        }
    }
    for (auto& s : slots)
    {
        if (! s.sounding)
            continue;
        for (int c = 0; c < numCh; ++c)
        {
            auto& ch = s.ch[(size_t)c];
            double* x = chans[c];
            auto k = ch.c;
            const auto d = ch.step;
            for (int i = 0; i < n; ++i)
            {
                k.g += d.g;
                k.k += d.k;
                k.m += d.m;
                x[i] += k.m * ch.bell.band (x[i], k.g, k.k);
            }
            ch.c = k;
        }
    }
}
}
