#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;

juce::AudioProcessorValueTreeState::ParameterLayout PrismaProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto add = [&l] (const juce::String& id, const juce::String& name, float lo, float hi, float def, float centre = 0.0f)
    {
        juce::NormalisableRange<float> r (lo, hi);
        if (centre > 0.0f) r.setSkewForCentre (centre);
        l.add (std::make_unique<APF> (juce::ParameterID { id, 1 }, name, r, def));
    };
    const float freqs[kBands] = { 25, 110, 650, 3500, 9000, 20000 };
    const float qs[kBands] = { 0.71f, 0.71f, 1.0f, 1.2f, 0.71f, 0.71f };
    const int types[kBands] = { 3, 1, 0, 0, 2, 4 };
    for (int i = 0; i < kBands; ++i)
    {
        const juce::String n (i), label = "Banda " + juce::String (i + 1) + " ";
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "on" + n, 1 }, label + "ativa", true));
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "type" + n, 1 }, label + "tipo",
               juce::StringArray { "Bell", "Low shelf", "High shelf", "Passa-altas", "Passa-baixas" }, types[i]));
        add ("f" + n, label + "freq", 20, 20000, freqs[i], 1000);
        add ("g" + n, label + "ganho", -18, 18, 0);
        add ("q" + n, label + "Q", 0.1f, 18, qs[i], 1.5f);
    }
    add ("depth", "Profundidade", 0, 1, 0.35f);
    add ("sharp", "Nitidez", 0, 1, 0.44f);
    add ("sel", "Seletividade", 0, 1, 0.5f);
    add ("atk", "Ataque (ms)", 1, 200, 10, 20);
    add ("rel", "Release (ms)", 10, 1000, 120, 150);
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "delta", 1 }, "Delta", false));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "auto", 1 }, "Auto gain", false));
    add ("drive", "Saturacao drive (dB)", 0, 24, 6);
    add ("out", "Saida (dB)", -12, 12, 0);
    add ("target", "Foco do supressor", 500, 12000, 4500, 3000);
    auto flag = [&l] (const char* id, const char* name, bool def)
    { l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); };
    flag ("power", "Ligado", true);
    flag ("supon", "Supressor ligado", true);
    flag ("saton", "Saturacao ligada", false);
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Modo do supressor",
           juce::StringArray { "Soft", "Medium", "Hard" }, 1));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "profile", 1 }, "Alvo da analise",
           juce::StringArray { "Equilibrio Limpo", "Voz em destaque", "Mais graves", "Mais brilho" }, 0));
    add ("smix", "Saturacao mix", 0, 1, 1);
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "stype", 1 }, "Saturacao tipo",
           juce::StringArray { "Fita", "Valvula", "Clip" }, 1));
    return l;
}

PrismaProcessor::PrismaProcessor()
    : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Out", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PRISMA", layout())
{
    for (int i = 0; i < kSize; ++i)
        window[(size_t) i] = std::sin (juce::MathConstants<float>::pi * (float) i / (float) kSize);
    licensed = licenca::jaAtivado();
}

bool PrismaProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto out = b.getMainOutputChannelSet();
    return out == b.getMainInputChannelSet()
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

std::array<float, 6> PrismaProcessor::makeBand (int type, double sr, float f, float q, float gainDb)
{
    using C = juce::dsp::IIR::ArrayCoefficients<float>;
    f = juce::jmin (f, (float) sr * 0.45f);
    const float g = juce::Decibels::decibelsToGain (gainDb);
    switch (type)
    {
        case 1:  return C::makeLowShelf (sr, f, q, g);
        case 2:  return C::makeHighShelf (sr, f, q, g);
        case 3:  return C::makeHighPass (sr, f, q);
        case 4:  return C::makeLowPass (sr, f, q);
        default: return C::makePeakFilter (sr, f, q, g);
    }
}

// Suaviza freq/ganho/Q para evitar estalos ao mexer nos controles.
void PrismaProcessor::updateEq()
{
    for (int i = 0; i < kBands; ++i)
    {
        const juce::String n (i);
        const float target[3] = { value ("f" + n), value ("g" + n), value ("q" + n) };
        for (int j = 0; j < 3; ++j) smooth[i][j] += 0.2f * (target[j] - smooth[i][j]);
        const auto co = makeBand ((int) value ("type" + n), getSampleRate(), smooth[i][0], smooth[i][2], smooth[i][1]);
        for (auto& ch : eq) *ch[i].coefficients = co;
    }
}

void PrismaProcessor::prepareToPlay (double sampleRate, int blockSize)
{
    maxBlock = juce::jmax (1, blockSize);
    const auto chans = (size_t) juce::jlimit (1, 2, getTotalNumOutputChannels());
    over = std::make_unique<juce::dsp::Oversampling<float>> (chans, 2, // 4x
        juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
    over->initProcessing ((size_t) maxBlock);
    mixer.prepare ({ sampleRate, (juce::uint32) maxBlock, (juce::uint32) chans });
    mixer.setWetLatency (over->getLatencyInSamples());
    mixer.setWetMixProportion (value ("saton") > 0.5f ? value ("smix") : 0.0f);
    mixer.reset();
    drive.reset (sampleRate * 4.0, 0.02);
    drive.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (value ("drive")));
    for (int i = 0; i < 2; ++i) dcIn[i] = dcOut[i] = 0.0f;
    for (auto& a : inFifo)  a.fill (0.0f);
    for (auto& a : outFifo) a.fill (0.0f);
    smoothedRed.fill (0.0f);
    pos = hopCount = 0;
    if (state == Running) state = Requested;
    for (int i = 0; i < kBands; ++i)
    {
        const juce::String n (i);
        smooth[i][0] = value ("f" + n); smooth[i][1] = value ("g" + n); smooth[i][2] = value ("q" + n);
    }
    updateEq();
    for (auto& ch : eq) for (auto& f : ch) f.reset();
    for (auto& f : soloFilter)
    {
        *f.coefficients = juce::dsp::IIR::ArrayCoefficients<float>::makeBandPass (sampleRate, 1000.0f, 1.0f);
        f.reset();
    }
    inPow = outPow = 0.0f;
    autoGain = 1.0f;
    setLatencySamples (kSize + juce::roundToInt (over->getLatencyInSamples()));
}

void PrismaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin (2, buffer.getNumChannels());

    float in = 0.0f; // energia de entrada, para o auto gain
    for (int ch = 0; ch < channels; ++ch) in += juce::square (buffer.getRMSLevel (ch, 0, buffer.getNumSamples()));

    for (int s = 0; s < buffer.getNumSamples(); ++s)
    {
        for (int c = 0; c < channels; ++c)
        {
            inFifo[(size_t) c][(size_t) pos] = buffer.getSample (c, s);
            buffer.setSample (c, s, outFifo[(size_t) c][(size_t) pos]);
            outFifo[(size_t) c][(size_t) pos] = 0.0f;
        }
        pos = (pos + 1) % kSize;
        if (++hopCount == kHop) { hopCount = 0; processFrame (channels); }
    }

    const bool active = licensed && value ("power") > 0.5f;
    const int soloBand = active ? solo.load() : -1;
    const bool delta = active && value ("delta") > 0.5f;
    const int total = buffer.getNumSamples();

    for (int start = 0; start < total; start += 32)
    {
        const int len = juce::jmin (32, total - start);
        updateEq();
        if (soloBand >= 0)
        {
            const auto co = juce::dsp::IIR::ArrayCoefficients<float>::makeBandPass (getSampleRate(),
                juce::jmin (smooth[soloBand][0], (float) getSampleRate() * 0.45f), juce::jmax (0.7f, smooth[soloBand][2]));
            for (int ch = 0; ch < channels; ++ch)
            {
                *soloFilter[ch].coefficients = co;
                auto* d = buffer.getWritePointer (ch, start);
                for (int s = 0; s < len; ++s) d[s] = soloFilter[ch].processSample (d[s]);
            }
            continue;
        }
        if (! active || delta) continue;
        for (int i = 0; i < kBands; ++i)
        {
            if (value ("on" + juce::String (i)) < 0.5f) continue;
            for (int ch = 0; ch < channels; ++ch)
            {
                auto* d = buffer.getWritePointer (ch, start);
                for (int s = 0; s < len; ++s) d[s] = eq[ch][i].processSample (d[s]);
            }
        }
    }
    saturate (buffer, channels, ! active || delta || soloBand >= 0);

    // Auto gain: iguala o volume medio de saida ao de entrada (limite de 12 dB).
    float target = 1.0f;
    if (active && ! delta && soloBand < 0 && value ("auto") > 0.5f && total > 0)
    {
        float out = 0.0f;
        for (int ch = 0; ch < channels; ++ch) out += juce::square (buffer.getRMSLevel (ch, 0, total));
        if (in > 1.0e-6f)
        {
            const float k = 1.0f - std::exp (-(float) total / (0.4f * (float) getSampleRate()));
            inPow += k * (in - inPow);
            outPow += k * (out - outPow);
        }
        if (outPow > 1.0e-9f) target = juce::jlimit (0.25f, 4.0f, std::sqrt (inPow / outPow));
    }
    buffer.applyGainRamp (0, total, autoGain, target);
    autoGain = target;
    const float gain = active ? juce::Decibels::decibelsToGain (value ("out")) : 1.0f;
    buffer.applyGainRamp (0, total, outGain, gain);
    outGain = gain;
    outLevel = juce::Decibels::gainToDecibels (buffer.getMagnitude (0, total), -90.0f);
}

void PrismaProcessor::saturate (juce::AudioBuffer<float>& buffer, int channels, bool bypass)
{
    const int type = (int) value ("stype");
    const float db = value ("drive");
    // Com a saturacao desligada, o caminho seco mantem a mesma latencia.
    mixer.setWetMixProportion (bypass || db <= 0.05f || value ("saton") < 0.5f ? 0.0f : value ("smix"));
    drive.setTargetValue (juce::Decibels::decibelsToGain (db));
    const float dc = 1.0f - juce::MathConstants<float>::twoPi * 10.0f / (float) getSampleRate();

    juce::dsp::AudioBlock<float> whole (buffer.getArrayOfWritePointers(), (size_t) channels, (size_t) buffer.getNumSamples());
    for (size_t start = 0; start < whole.getNumSamples(); start += (size_t) maxBlock)
    {
        auto block = whole.getSubBlock (start, juce::jmin ((size_t) maxBlock, whole.getNumSamples() - start));
        mixer.pushDrySamples (block);
        auto up = over->processSamplesUp (block);
        for (size_t s = 0; s < up.getNumSamples(); ++s)
        {
            const float g = drive.getNextValue(), makeup = 1.0f / std::sqrt (g);
            for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
            {
                auto* d = up.getChannelPointer (ch);
                const float x = d[s] * g;
                const float y = type == 0 ? std::tanh (x)
                              : type == 1 ? std::tanh (x + 0.3f) - std::tanh (0.3f) // assimetrica: harmonicos pares
                                          : juce::jlimit (-1.0f, 1.0f, x);
                d[s] = y * makeup;
            }
        }
        over->processSamplesDown (block);
        for (size_t ch = 0; ch < block.getNumChannels(); ++ch) // remove DC
        {
            auto* d = block.getChannelPointer (ch);
            for (size_t s = 0; s < block.getNumSamples(); ++s)
            {
                const float y = d[s] - dcIn[ch] + dc * dcOut[ch];
                dcIn[ch] = d[s];
                d[s] = dcOut[ch] = y;
            }
        }
        mixer.mixWetSamples (block);
    }
}

void PrismaProcessor::processFrame (int channels)
{
    for (int c = 0; c < channels; ++c)
    {
        auto& x = freq[(size_t) c];
        x.fill (0.0f);
        for (int i = 0; i < kSize; ++i)
            x[(size_t) i] = inFifo[(size_t) c][(size_t) ((pos + i) % kSize)] * window[(size_t) i];
        fft.performRealOnlyForwardTransform (x.data(), true);
    }

    // Detecção ligada entre canais, para não deslocar a imagem estéreo.
    std::array<float, kBins> db {}, red {};
    std::array<float, kBins + 1> prefix {};
    float loudest = -120.0f;
    for (int k = 0; k < kBins; ++k)
    {
        float p = 0.0f;
        for (int c = 0; c < channels; ++c)
        {
            const float re = freq[(size_t) c][(size_t) (2 * k)], im = freq[(size_t) c][(size_t) (2 * k + 1)];
            p = juce::jmax (p, re * re + im * im);
        }
        db[(size_t) k] = juce::Decibels::gainToDecibels (std::sqrt (p) * 4.0f / (float) kSize, -120.0f);
        loudest = juce::jmax (loudest, db[(size_t) k]);
        prefix[(size_t) k + 1] = prefix[(size_t) k] + db[(size_t) k];
        spectrumDb[(size_t) k] = db[(size_t) k];
    }

    if (state == Requested)
    {
        accum.fill (0.0);
        frames = 0;
        targetFrames = juce::jmax (1, (int) (seconds * getSampleRate() / kHop));
        progress = 0.0f;
        state = Running;
    }
    if (state == Running && loudest > -60.0f) // ignora silêncio
    {
        for (int k = 0; k < kBins; ++k)
            accum[(size_t) k] += std::pow (10.0, db[(size_t) k] / 10.0);
        progress = (float) ++frames / (float) targetFrames;
        if (frames >= targetFrames)
        {
            int expected = Running;
            state.compare_exchange_strong (expected, Done);
        }
    }

    const bool on = licensed && value ("power") > 0.5f && value ("supon") > 0.5f;
    const int mode = (int) value ("mode");
    const float amount = mode == 0 ? 0.6f : mode == 1 ? 1.0f : 1.6f, focus = value ("target");
    const float depth = on ? value ("depth") : 0.0f, sharp = value ("sharp");
    const float threshold = juce::jmap (value ("sel"), 3.0f, 15.0f);
    const float width = juce::jmap (sharp, 0.35f, 0.08f); // fração da frequência
    const float frameMs = 1000.0f * kHop / (float) getSampleRate();
    const float atk = std::exp (-frameMs / value ("atk")), rel = std::exp (-frameMs / value ("rel"));

    for (int k = 2; k < kBins; ++k)
    {
        const int half = juce::jmax (3, (int) ((float) k * width));
        const int lo = juce::jmax (0, k - half), hi = juce::jmin (kBins - 1, k + half);
        const float envelope = (prefix[(size_t) hi + 1] - prefix[(size_t) lo]) / (float) (hi - lo + 1);
        if (db[(size_t) k] > -80.0f)
            red[(size_t) k] = juce::jlimit (0.0f, 24.0f, (db[(size_t) k] - envelope - threshold) * depth * 2.0f * amount
                * (0.35f + 0.9f * std::exp (-0.5f * juce::square (std::log2 ((float) k * (float) getSampleRate() / kSize / focus) / 1.5f))));
    }

    for (int k = 0; k < kBins; ++k)
    {
        const float target = juce::jmax (red[(size_t) k], 0.6f * red[(size_t) juce::jmax (0, k - 1)],
                                         0.6f * red[(size_t) juce::jmin (kBins - 1, k + 1)]);
        auto& r = smoothedRed[(size_t) k];
        const float coef = target > r ? atk : rel;
        r = coef * r + (1.0f - coef) * target;
        reductionDb[(size_t) k] = r;
    }

    const bool delta = licensed && value ("power") > 0.5f && value ("delta") > 0.5f;
    for (int c = 0; c < channels; ++c)
    {
        auto& x = freq[(size_t) c];
        for (int k = 0; k < kBins; ++k)
        {
            float g = juce::Decibels::decibelsToGain (-smoothedRed[(size_t) k]);
            if (delta) g = 1.0f - g;
            x[(size_t) (2 * k)] *= g;
            x[(size_t) (2 * k + 1)] *= g;
        }
        fft.performRealOnlyInverseTransform (x.data());
        for (int i = 0; i < kSize; ++i)
            outFifo[(size_t) c][(size_t) ((pos + i) % kSize)] += x[(size_t) i] * window[(size_t) i] * 0.5f;
    }
}

void PrismaProcessor::startAnalysis (int s)
{
    seconds = s;
    progress = 0.0f;
    report.clear();
    state = Requested;
}

void PrismaProcessor::setValue (const juce::String& id, float v)
{
    auto* p = apvts.getParameter (id);
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (v));
    p->endChangeGesture();
}

// Assistente baseado em estatistica espectral (nao e rede neural).
void PrismaProcessor::applySuggestions()
{
    if (state != Done) return;
    constexpr int N = 90;
    const double binHz = getSampleRate() / kSize;
    std::array<double, N> f {}, level {}, res {};
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (int i = 0; i < N; ++i)
    {
        f[(size_t) i] = 40.0 * std::pow (400.0, (double) i / (N - 1));
        const int lo = juce::jlimit (1, kBins - 1, (int) (f[(size_t) i] * 0.944 / binHz));
        const int hi = juce::jlimit (lo, kBins - 1, (int) (f[(size_t) i] * 1.059 / binHz));
        double p = 0;
        for (int k = lo; k <= hi; ++k) p += accum[(size_t) k];
        level[(size_t) i] = 10.0 * std::log10 (p / ((hi - lo + 1) * juce::jmax (1, frames)) + 1.0e-12);
        const double x = std::log2 (f[(size_t) i]), y = level[(size_t) i];
        sx += x; sy += y; sxx += x * x; sxy += x * y;
    }
    const double slope = (N * sxy - sx * sy) / (N * sxx - sx * sx), icept = (sy - slope * sx) / N;
    for (size_t i = 0; i < N; ++i) res[i] = level[i] - (icept + slope * std::log2 (f[i]));

    auto mean = [&] (double lo, double hi)
    {
        double sum = 0; int count = 0;
        for (size_t i = 0; i < N; ++i) if (f[i] >= lo && f[i] < hi) { sum += res[i]; ++count; }
        return sum / juce::jmax (1, count);
    };
    auto peak = [&] (double lo, double hi)
    {
        size_t best = 0; bool found = false;
        for (size_t i = 0; i < N; ++i)
            if (f[i] >= lo && f[i] < hi && (! found || std::abs (res[i]) > std::abs (res[best]))) { best = i; found = true; }
        return best;
    };
    const int profile = (int) value ("profile");
    const size_t a = peak (200, 1500), b = peak (1500, 7000);
    const double low = -0.5 * mean (40, 200) + (profile == 2 ? 2.0 : profile == 1 ? -1.0 : 0.0);
    const double mid = -0.5 * res[b] + (profile == 1 ? 1.5 : 0.0);
    const double air = -0.4 * mean (7000, 16000) + (profile == 3 ? 2.0 : 0.0);
    auto band = [this] (int i, int type, double freqHz, double gainDb)
    {
        const juce::String n (i);
        setValue ("on" + n, 1); setValue ("type" + n, (float) type); setValue ("f" + n, (float) freqHz);
        setValue ("g" + n, (float) juce::jlimit (-6.0, 4.0, gainDb));
    };
    band (0, 3, 30, 0);
    band (1, 1, 110, low);
    band (2, 0, f[a], -0.5 * res[a]);
    band (3, 0, f[b], mid);
    band (4, 2, 9000, air);

    size_t harsh = peak (1500, 9000);
    for (size_t i = 0; i < N; ++i) if (f[i] >= 1500 && f[i] < 9000 && res[i] > res[harsh]) harsh = i;
    setValue ("target", (float) f[harsh]);
    setValue ("depth", (float) juce::jlimit (0.15, 0.7, 0.2 + 0.05 * res[harsh]));
    setValue ("supon", 1);
    report = "Correcao aplicada.";
    state = Idle;
}

void PrismaProcessor::applyPreset (int index)
{
    if (index < 0 || index >= kNumPresets) return;
    const auto& pr = kPresets[index];
    const float f[kBands] = { juce::jmax (25.0f, pr.hp), pr.f1, pr.f2, pr.f3, juce::jmax (5000.0f, pr.f4), 20000 };
    const float g[kBands] = { 0, pr.g1, pr.g2, pr.g3, pr.ar + 0.5f * pr.g4, 0 };
    const int types[kBands] = { 3, 1, 0, 0, 2, 4 };
    for (int i = 0; i < kBands; ++i)
    {
        const juce::String n (i);
        setValue ("on" + n, 1.0f);
        setValue ("type" + n, (float) types[i]);
        setValue ("f" + n, f[i]); setValue ("g" + n, g[i]);
        setValue ("q" + n, i == 2 || i == 3 ? 1.0f : 0.71f);
    }
    setValue ("depth", pr.sup); setValue ("drive", pr.drive);
    setValue ("supon", 1); setValue ("saton", pr.drive > 0 ? 1.0f : 0.0f);
    setValue ("delta", 0); solo = -1;
}

void PrismaProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void PrismaProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* PrismaProcessor::createEditor() { return new PrismaEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PrismaProcessor(); }
