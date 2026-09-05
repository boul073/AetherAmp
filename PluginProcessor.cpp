#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

ADHSAmplifierAudioProcessor::ADHSAmplifierAudioProcessor()
    : AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
#if ! JucePlugin_IsSynth
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
#endif
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
    ),
    apvts(*this, nullptr, "Parameters", createParameterLayout())
{
}

ADHSAmplifierAudioProcessor::~ADHSAmplifierAudioProcessor()
{
}

juce::AudioProcessorValueTreeState::ParameterLayout ADHSAmplifierAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>("input", "Input", juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("output", "Output", juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f));

    // Pédale TS9
    params.push_back(std::make_unique<juce::AudioParameterBool>("ts9_on", "TS9 Enable", false));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("ts9_drive", "TS9 Drive", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 2.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("ts9_tone", "TS9 Tone", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("ts9_level", "TS9 Level", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 7.0f));

    // Dynamique
    params.push_back(std::make_unique<juce::AudioParameterFloat>("gate_threshold", "Noise Gate", juce::NormalisableRange<float>(-60.0f, 0.0f, 0.1f), -40.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("comp_threshold", "Compressor", juce::NormalisableRange<float>(-40.0f, 0.0f, 0.1f), -20.0f));

    // Préampli & Tone Stack
    params.push_back(std::make_unique<juce::AudioParameterFloat>("gain", "Gain", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 6.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("bass", "Bass", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("mid", "Mid", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("treble", "Treble", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("presence", "Presence", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("depth", "Depth", juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 5.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("master", "Master", juce::NormalisableRange<float>(-40.0f, 12.0f, 0.1f), 0.0f));

    // Paramètres IR, Cabinet On/Off, Modèle d'ampli et Filtres Cabinet
    params.push_back(std::make_unique<juce::AudioParameterFloat>("ir_level", "IR Level", juce::NormalisableRange<float>(0.0f, 36.0f, 0.1f), 12.0f));
    params.push_back(std::make_unique<juce::AudioParameterBool>("ir_on", "IR Enable", true));

    // amp_model contient maintenant 6 choix pour correspondre a la liste de l'editeur
    // (Neural Amp (NAM) ajoute en avant-dernier, Bypass reste en dernier)
    params.push_back(std::make_unique<juce::AudioParameterChoice>("amp_model", "Amp Model", juce::StringArray{ "Mesa Dual Rectifier", "Marshall JCM 800", "Marshall JCM 900", "ADHS Custom", "Neural Amp (NAM)", "Bypass" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>("hpf", "HPF Frequency", juce::NormalisableRange<float>(20.0f, 200.0f, 1.0f, 0.5f), 80.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>("lpf", "LPF Frequency", juce::NormalisableRange<float>(3000.0f, 20000.0f, 10.0f, 0.5f), 10000.0f));

    // Neural Amp Modeler (NAM) : actif/inactif
    params.push_back(std::make_unique<juce::AudioParameterBool>("nam_on", "Neural Amp Enable", false));

    // Mix disto/propre : 100% = comportement identique a avant (tout distordu)
    params.push_back(std::make_unique<juce::AudioParameterFloat>("dist_mix", "Distortion Mix", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));

    // Accordeur integre
    params.push_back(std::make_unique<juce::AudioParameterBool>("tuner_on", "Tuner", false));

    // Largeur stereo : 100% = neutre (stereo d'origine), 0% = mono, 200% = tres large
    params.push_back(std::make_unique<juce::AudioParameterFloat>("stereo_width", "Stereo Width", juce::NormalisableRange<float>(0.0f, 200.0f, 0.1f), 100.0f));

    return { params.begin(), params.end() };
}

const juce::String ADHSAmplifierAudioProcessor::getName() const { return JucePlugin_Name; }
bool ADHSAmplifierAudioProcessor::acceptsMidi() const { return true; }
bool ADHSAmplifierAudioProcessor::producesMidi() const { return false; }
bool ADHSAmplifierAudioProcessor::isMidiEffect() const { return false; }
double ADHSAmplifierAudioProcessor::getTailLengthSeconds() const { return 0.0; }

int ADHSAmplifierAudioProcessor::getNumPrograms() { return 1; }
int ADHSAmplifierAudioProcessor::getCurrentProgram() { return 0; }
void ADHSAmplifierAudioProcessor::setCurrentProgram(int) {}
const juce::String ADHSAmplifierAudioProcessor::getProgramName(int) { return {}; }
void ADHSAmplifierAudioProcessor::changeProgramName(int, const juce::String&) {}

void ADHSAmplifierAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<uint32_t> (samplesPerBlock);
    spec.numChannels = static_cast<uint32_t> (getTotalNumOutputChannels());

    compressor.prepare(spec);
    convolution.prepare(spec);

    compressor.setAttack(10.0f);
    compressor.setRelease(100.0f);
    compressor.setRatio(2.5f);

    // Gate maison : remise a zero de l'enveloppe/etat d'ouverture
    for (int ch = 0; ch < 2; ++ch)
    {
        gateEnvelope[ch] = 0.0f;
        gateGain[ch] = 0.0f;
        gateIsOpen[ch] = false;
    }

    // Suréchantillonnage : prépare les filtres internes pour la taille de bloc
    // maximale, et informe le host de la latence ajoutée (compensation auto).
    oversampling.initProcessing(static_cast<size_t>(samplesPerBlock));

    // Tone stack : les filtres tournent au débit suréchantillonné (comme le
    // reste du préampli), donc on leur donne la vraie fréquence effective.
    const auto osFactorForPrep = static_cast<double>(oversampling.getOversamplingFactor());
    juce::dsp::ProcessSpec toneSpec;
    toneSpec.sampleRate = sampleRate * osFactorForPrep;
    toneSpec.maximumBlockSize = static_cast<uint32_t>(samplesPerBlock) * static_cast<uint32_t>(osFactorForPrep);
    toneSpec.numChannels = 1; // un filtre = un seul canal, on a un exemplaire par canal

    for (int ch = 0; ch < 2; ++ch)
    {
        depthFilter[ch].prepare(toneSpec);
        bassFilter[ch].prepare(toneSpec);
        midFilter[ch].prepare(toneSpec);
        trebleFilter[ch].prepare(toneSpec);
        presenceFilter[ch].prepare(toneSpec);

        depthFilter[ch].reset();
        bassFilter[ch].reset();
        midFilter[ch].reset();
        trebleFilter[ch].reset();
        presenceFilter[ch].reset();
    }

    // Remise à zéro de la mémoire des filtres du préampli
    for (int ch = 0; ch < 2; ++ch)
    {
        hpPrevIn[ch] = hpPrevOut[ch] = ts9FilterState[ch] = 0.0f;
        dcBlockerPrevIn[ch] = dcBlockerPrevOut[ch] = 0.0f;
    }

    // NAM : on met en cache le sample rate / la taille de bloc (utile quand on
    // charge un modele en dehors de processBlock), et on prepare les buffers
    // temporaires une bonne fois pour toutes (jamais alloues pendant l'audio).
    cachedSampleRate = sampleRate;
    cachedBlockSize = samplesPerBlock;
    namBufferIn.resize(static_cast<size_t>(samplesPerBlock));
    namBufferOut.resize(static_cast<size_t>(samplesPerBlock));

    // Mix disto/propre : buffer sec pre-alloue a la bonne taille
    dryBuffer.setSize(2, samplesPerBlock, false, false, true);

    // Accordeur : on repart d'un buffer d'analyse vide
    {
        const juce::SpinLock::ScopedLockType lock(tunerBufferLock);
        tunerBuffer.fill(0.0f);
        tunerWritePos = 0;
    }

    {
        const juce::SpinLock::ScopedLockType lock(namModelLock);
        if (namModel != nullptr)
            namModel->Reset(sampleRate, samplesPerBlock);
    }

    updateLatency();
}

void ADHSAmplifierAudioProcessor::updateLatency()
{
    // NB : nam::DSP n'expose pas de GetLatency() dans cette version de la
    // librairie — on se limite donc à la latence du suréchantillonnage,
    // qui reste la partie la plus significative dans tous les cas.
    setLatencySamples(static_cast<int>(oversampling.getLatencyInSamples()));
}

void ADHSAmplifierAudioProcessor::releaseResources()
{
    compressor.reset();
    convolution.reset();
    oversampling.reset();
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool ADHSAmplifierAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

#if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
#endif

    return true;
#endif
}
#endif

void ADHSAmplifierAudioProcessor::loadImpulseResponse(const juce::File& file)
{
    if (!file.existsAsFile())
    {
        DBG("Erreur : Le fichier IR n'existe pas -> " + file.getFullPathName());
        return;
    }

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));

    if (reader != nullptr)
    {
        DBG("Succes : Lecture du fichier IR -> " + file.getFileName());

        juce::AudioBuffer<float> tempBuffer(static_cast<int>(reader->numChannels), static_cast<int>(reader->lengthInSamples));
        reader->read(&tempBuffer, 0, static_cast<int>(reader->lengthInSamples), 0, true, true);

        convolution.loadImpulseResponse(
            std::move(tempBuffer),
            reader->sampleRate,
            juce::dsp::Convolution::Stereo::yes,
            juce::dsp::Convolution::Trim::no,
            juce::dsp::Convolution::Normalise::yes
        );
    }
}

void ADHSAmplifierAudioProcessor::loadNamModel(const juce::File& file)
{
    if (!file.existsAsFile())
    {
        DBG("Erreur : le fichier NAM n'existe pas -> " + file.getFullPathName());
        return;
    }

    try
    {
        // std::filesystem::u8path : convertit le chemin (avec accents/espaces
        // eventuels) en chemin systeme compris par la librairie NAM.
        auto path = std::filesystem::u8path(file.getFullPathName().toStdString());
        std::unique_ptr<nam::DSP> newModel = nam::get_dsp(path);

        if (newModel == nullptr)
        {
            DBG("Erreur : nam::get_dsp() n'a pas pu charger le modele (fichier invalide ?)");
            return;
        }

        // Le moteur NAM attend un modele mono (1 entree, 1 sortie) : on verifie
        // avant de l'utiliser, pour eviter un plantage plus loin dans processBlock.
        if (newModel->NumInputChannels() != 1 || newModel->NumOutputChannels() != 1)
        {
            DBG("Erreur : ce modele NAM n'est pas mono (in=" + juce::String(newModel->NumInputChannels())
                + " out=" + juce::String(newModel->NumOutputChannels()) + "), non supporte pour l'instant.");
            return;
        }

        // Prepare le modele au sample rate / bloc actuels AVANT de le rendre actif
        // (comme le fait le plugin NAM officiel) — evite tout traitement audio
        // pendant que le modele s'initialise.
        newModel->Reset(cachedSampleRate, cachedBlockSize);

        {
            const juce::SpinLock::ScopedLockType lock(namModelLock);
            namModel = std::move(newModel);
        }

        currentNamFile = file;
        updateLatency();
        DBG("NAM charge avec succes : " + file.getFileName());
    }
    catch (const std::exception& e)
    {
        DBG("Erreur lors du chargement du modele NAM : " + juce::String(e.what()));
    }
}

void ADHSAmplifierAudioProcessor::copyTunerSnapshot(TunerBufferArray& dest) const
{
    const juce::SpinLock::ScopedLockType lock(tunerBufferLock);
    dest = tunerBuffer;
}

void ADHSAmplifierAudioProcessor::applyHysteresisGate(juce::AudioBuffer<float>& buffer, float closeThresholdDb)
{
    // 2 seuils : la porte s'OUVRE 3dB au-dessus du seuil regle, et se FERME
    // seulement en repassant sous le seuil regle lui-meme. Cet ecart (hysteresis)
    // empeche la porte de "clignoter" quand le signal oscille pile au seuil.
    const float openThresholdDb = closeThresholdDb + 3.0f;
    const float openThresholdLin = juce::Decibels::decibelsToGain(openThresholdDb);
    const float closeThresholdLin = juce::Decibels::decibelsToGain(closeThresholdDb);

    const float sr = static_cast<float>(juce::jmax(1.0, getSampleRate()));
    const float attackCoeff = 1.0f - std::exp(-1.0f / (0.002f * sr));  // ~2 ms
    const float releaseCoeff = 1.0f - std::exp(-1.0f / (0.100f * sr)); // ~100 ms

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float in = std::abs(channelData[sample]);
            float envCoeff = (in > gateEnvelope[channel]) ? attackCoeff : releaseCoeff;
            gateEnvelope[channel] += envCoeff * (in - gateEnvelope[channel]);

            if (!gateIsOpen[channel] && gateEnvelope[channel] > openThresholdLin)
                gateIsOpen[channel] = true;
            else if (gateIsOpen[channel] && gateEnvelope[channel] < closeThresholdLin)
                gateIsOpen[channel] = false;

            float targetGain = gateIsOpen[channel] ? 1.0f : 0.0f;
            float gainCoeff = (targetGain > gateGain[channel]) ? attackCoeff : releaseCoeff;
            gateGain[channel] += gainCoeff * (targetGain - gateGain[channel]);

            channelData[sample] *= gateGain[channel];
        }
    }
}

void ADHSAmplifierAudioProcessor::startMidiLearn(const juce::String& paramId)
{
    const juce::SpinLock::ScopedLockType lock(midiLearnLock);
    pendingLearnParamId = paramId;
}

void ADHSAmplifierAudioProcessor::cancelMidiLearn()
{
    const juce::SpinLock::ScopedLockType lock(midiLearnLock);
    pendingLearnParamId.clear();
}

juce::String ADHSAmplifierAudioProcessor::getMidiLearnStatusText() const
{
    const juce::SpinLock::ScopedLockType lock(midiLearnLock);
    if (pendingLearnParamId.isNotEmpty())
        return "En attente d'un CC pour " + pendingLearnParamId + "...";
    if (lastLearnedInfo.isNotEmpty())
        return lastLearnedInfo;
    return "Aucun mapping";
}

void ADHSAmplifierAudioProcessor::clearMidiLearnMappings()
{
    const juce::SpinLock::ScopedLockType lock(midiLearnLock);
    ccToParamId.clear();
    lastLearnedInfo = "Mappings effaces";
}

void ADHSAmplifierAudioProcessor::applyStereoWidth(juce::AudioBuffer<float>& buffer, float widthAmt)
{
    if (buffer.getNumChannels() != 2)
        return;

    auto* left = buffer.getWritePointer(0);
    auto* right = buffer.getWritePointer(1);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        float mid = (left[sample] + right[sample]) * 0.5f;
        float side = (left[sample] - right[sample]) * 0.5f * widthAmt;

        left[sample] = mid + side;
        right[sample] = mid - side;
    }
}

void ADHSAmplifierAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    // --- MIDI Learn : lecture des CC entrants ---
    // NB : setValueNotifyingHost() est appelee ici depuis le thread audio, ce qui
    // n'est pas l'ideal en toute rigueur, mais c'est une pratique courante et
    // acceptee pour le pilotage MIDI CC dans beaucoup de plugins existants.
    for (const auto metadata : midiMessages)
    {
        auto msg = metadata.getMessage();
        if (!msg.isController())
            continue;

        int cc = msg.getControllerNumber();
        int ccValue = msg.getControllerValue(); // 0-127
        juce::String mappedParam;

        {
            const juce::SpinLock::ScopedLockType lock(midiLearnLock);
            if (pendingLearnParamId.isNotEmpty())
            {
                ccToParamId[cc] = pendingLearnParamId;
                lastLearnedInfo = pendingLearnParamId + " -> CC" + juce::String(cc);
                pendingLearnParamId.clear();
            }

            auto it = ccToParamId.find(cc);
            if (it != ccToParamId.end())
                mappedParam = it->second;
        }

        if (mappedParam.isNotEmpty())
        {
            if (auto* param = apvts.getParameter(mappedParam))
                param->setValueNotifyingHost(static_cast<float>(ccValue) / 127.0f);
        }
    }

    // VU-mètre d'entrée : mesuré avant tout traitement
    inputPeakLevel.store(buffer.getMagnitude(0, buffer.getNumSamples()));

    // --- Accordeur ---
    // Quand actif : on remplit juste le buffer d'analyse (mono) et on coupe le
    // son de sortie, sans faire tourner le reste de la chaine (gate/disto/IR...).
    bool tunerOn = apvts.getRawParameterValue("tuner_on")->load() > 0.5f;
    if (tunerOn)
    {
        {
            const juce::SpinLock::ScopedLockType lock(tunerBufferLock);
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float monoSample = 0.0f;
                for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                    monoSample += buffer.getReadPointer(channel)[sample];
                monoSample /= static_cast<float>(juce::jmax(1, buffer.getNumChannels()));

                tunerBuffer[static_cast<size_t>(tunerWritePos)] = monoSample;
                tunerWritePos = (tunerWritePos + 1) % tunerBufferSize;
            }
        }

        buffer.clear();
        outputPeakLevel.store(0.0f);
        return;
    }

    float inputParam = apvts.getRawParameterValue("input")->load();
    float gateThresh = apvts.getRawParameterValue("gate_threshold")->load();
    float compThresh = apvts.getRawParameterValue("comp_threshold")->load();

    bool  ts9On = apvts.getRawParameterValue("ts9_on")->load() > 0.5f;
    float ts9Drive = apvts.getRawParameterValue("ts9_drive")->load();
    float ts9Tone = apvts.getRawParameterValue("ts9_tone")->load();
    float ts9Level = apvts.getRawParameterValue("ts9_level")->load();

    int   ampModelChoice = static_cast<int>(apvts.getRawParameterValue("amp_model")->load());
    bool  irOn = apvts.getRawParameterValue("ir_on")->load() > 0.5f;
    float irLevelParam = apvts.getRawParameterValue("ir_level")->load();
    float irLevelGain = juce::Decibels::decibelsToGain(irLevelParam);

    float inputGain = juce::Decibels::decibelsToGain(inputParam);

    // --- Lissage des gains (voir explication dans PluginProcessor.h) ---
    float masterParamForSmoothing = apvts.getRawParameterValue("master")->load();
    float targetMasterGain = juce::Decibels::decibelsToGain(masterParamForSmoothing);

    if (!gainSmoothingInitialised)
    {
        smoothedInputGain = inputGain;
        smoothedMasterGain = targetMasterGain;
        smoothedIrLevelGain = irLevelGain;
        gainSmoothingInitialised = true;
    }
    else
    {
        const float smoothingCoeff = 0.25f; // ~4 blocs pour rejoindre la cible
        smoothedInputGain += smoothingCoeff * (inputGain - smoothedInputGain);
        smoothedMasterGain += smoothingCoeff * (targetMasterGain - smoothedMasterGain);
        smoothedIrLevelGain += smoothingCoeff * (irLevelGain - smoothedIrLevelGain);
    }

    compressor.setThreshold(compThresh);

    juce::dsp::AudioBlock<float> block(buffer);
    applyHysteresisGate(buffer, gateThresh);
    compressor.process(juce::dsp::ProcessContextReplacing<float>(block));

    // Mix disto/propre : on garde une copie du signal ICI (juste avant la
    // distorsion, apres gate/compresseur), avec le meme gain d'entree lisse
    // que la branche "wet" — remelangee plus bas selon "dist_mix".
    dryBuffer.setSize(buffer.getNumChannels(), buffer.getNumSamples(), false, false, true);
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        dryBuffer.copyFrom(channel, 0, buffer, channel, 0, buffer.getNumSamples());
    {
        for (int channel = 0; channel < dryBuffer.getNumChannels(); ++channel)
        {
            auto* d = dryBuffer.getWritePointer(channel);
            for (int sample = 0; sample < dryBuffer.getNumSamples(); ++sample)
                d[sample] *= smoothedInputGain;
        }
    }

    // NAM (Neural Amp Modeler) : si actif ET qu'un modele est charge, on part
    // sur un chemin de traitement totally separe (voir processNamPath),
    // au taux d'echantillonnage normal — pas de surechantillonnage pour la NAM.
    bool namOn = apvts.getRawParameterValue("nam_on")->load() > 0.5f;
    bool useRealNam = (ampModelChoice == 4) && namOn;
    if (useRealNam)
    {
        const juce::SpinLock::ScopedLockType lock(namModelLock);
        useRealNam = (namModel != nullptr);
    }

    if (useRealNam)
    {
        processNamPath(buffer);
    }
    else
    {
        float gainParam = apvts.getRawParameterValue("gain")->load();
        float bassParam = apvts.getRawParameterValue("bass")->load();
        float midParam = apvts.getRawParameterValue("mid")->load();
        float trebleParam = apvts.getRawParameterValue("treble")->load();
        float presenceParam = apvts.getRawParameterValue("presence")->load();
        float depthParam = apvts.getRawParameterValue("depth")->load();

        float normalizedGain = gainParam / 10.0f;
        float dynamicGain = std::pow(normalizedGain, 2.3f);

        float preampDrive = 1.0f + (dynamicGain * 500.0f);
        float volumeCompensation = 1.8f - (0.8f * normalizedGain);

        float bassVal = (bassParam - 5.0f) / 5.0f;
        float midVal = (midParam - 5.0f) / 5.0f;
        float trebleVal = (trebleParam - 5.0f) / 5.0f;
        float presenceVal = (presenceParam - 5.0f) / 5.0f;
        float depthVal = (depthParam - 5.0f) / 5.0f;

        float ts9DriveCoeff = 1.0f + (ts9Drive * 5.0f);
        float ts9ToneFilter = ts9Tone / 10.0f;
        float ts9LevelBoost = 0.1f + (ts9Level / 10.0f) * 6.0f;

        // (masterLinear : on utilise le gain lisse calcule plus haut, smoothedMasterGain)

        // --- Suréchantillonnage : monte le signal à x4 avant le préampli/tone stack,
        // pour que les tanh()/pow() ne génèrent pas d'aliasing (repliement spectral) ---
        auto oversampledBlock = oversampling.processSamplesUp(block);
        const int  osFactor = static_cast<int>(oversampling.getOversamplingFactor());
        const auto osNumSamples = static_cast<int>(oversampledBlock.getNumSamples());

        // Recalcule les coefficients des filtres 1 pole pour qu'ils gardent le meme
        // comportement (meme frequence de coupure ressentie) au debit surechantillonne.
        auto scaleAlpha = [osFactor](float alpha) { return 1.0f - std::pow(1.0f - alpha, 1.0f / (float)osFactor); };
        auto scalePole = [osFactor](float pole) { return std::pow(pole, 1.0f / (float)osFactor); };

        const float ts9FilterCoeff = scaleAlpha(0.35f);
        const float hpPoleCoeff = scalePole(0.85f);
        const float dcBlockerPole = scalePole(0.9995f); // coupure tres basse (~qq Hz), retire juste le DC

        // --- Tone stack : calcule les coefficients des 5 filtres shelf/peak pour ce
        // bloc (a partir des reglages actuels), partages entre les 2 canaux ---
        {
            const double toneSampleRate = getSampleRate() * static_cast<double>(osFactor);
            auto dbToGain = [](float db) { return juce::Decibels::decibelsToGain(db); };

            auto depthCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(toneSampleRate, 80.0f, 0.707f, dbToGain(depthVal * 15.0f));
            auto bassCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(toneSampleRate, 150.0f, 0.707f, dbToGain(bassVal * 15.0f));
            auto midCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(toneSampleRate, 650.0f, 0.8f, dbToGain(midVal * 12.0f));
            auto trebleCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(toneSampleRate, 2800.0f, 0.707f, dbToGain(trebleVal * 15.0f));
            auto presenceCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(toneSampleRate, 5500.0f, 0.707f, dbToGain(presenceVal * 15.0f));

            for (int ch = 0; ch < 2; ++ch)
            {
                depthFilter[ch].coefficients = depthCoeffs;
                bassFilter[ch].coefficients = bassCoeffs;
                midFilter[ch].coefficients = midCoeffs;
                trebleFilter[ch].coefficients = trebleCoeffs;
                presenceFilter[ch].coefficients = presenceCoeffs;
            }
        }

        for (int channel = 0; channel < totalNumInputChannels; ++channel)
        {
            auto* channelData = oversampledBlock.getChannelPointer(channel);

            for (int sample = 0; sample < osNumSamples; ++sample)
            {
                float x = channelData[sample] * smoothedInputGain;

                // 1. TS9 Overdrive
                if (ts9On)
                {
                    ts9FilterState[channel] = ts9FilterState[channel] + ts9FilterCoeff * (x - ts9FilterState[channel]);
                    float ts9MidBoost = x + (x - ts9FilterState[channel]) * (0.5f + ts9ToneFilter * 1.5f);

                    float drivenX = ts9MidBoost * ts9DriveCoeff;
                    if (drivenX > 0.0f)
                        x = std::tanh(drivenX);
                    else
                        x = std::tanh(drivenX * 0.7f);

                    x *= ts9LevelBoost;
                }

                // 2. Modèles d'amplis
                if (ampModelChoice == 4) // === NEURAL AMP (NAM) — moteur pas encore branché ===
                {
                    // TODO : une fois NeuralAmpModelerCore integre au projet (voir
                    // loadNamModel()), remplacer ce bloc par le vrai traitement du
                    // reseau de neurones. En attendant, le signal passe en clair
                    // pour que le plugin reste utilisable normalement.
                    float cleanAmount = 1.0f + (dynamicGain * 40.0f);
                    x *= cleanAmount;
                    x = std::tanh(x * (1.0f + dynamicGain * 10.0f));
                }
                else if (ampModelChoice == 5) // === MODE BYPASS ===
                {
                    float cleanAmount = 1.0f + (dynamicGain * 80.0f);
                    x *= cleanAmount;
                    x = std::tanh(x * (1.5f + dynamicGain * 30.0f));
                }
                else
                {
                    float hpX = x - hpPrevIn[channel] + hpPoleCoeff * hpPrevOut[channel];
                    hpPrevIn[channel] = x;
                    hpPrevOut[channel] = hpX;
                    x = hpX;

                    x *= preampDrive;

                    if (ampModelChoice == 0) // === MESA DUAL RECTIFIER ===
                    {
                        x = std::tanh(x * (0.8f + 20.0f * dynamicGain));
                        if (dynamicGain > 0.01f)
                        {
                            float asymmetry = 0.35f - 0.15f * dynamicGain;
                            if (x > 0.0f) x = std::pow(std::abs(x), asymmetry) * 9.0f;
                            else         x = -std::pow(std::abs(x), asymmetry) * 9.0f;
                        }
                    }
                    else if (ampModelChoice == 1) // === MARSHALL JCM 800 ===
                    {
                        x = std::tanh(x * (0.9f + 18.0f * dynamicGain));
                        if (dynamicGain > 0.01f)
                        {
                            if (x > 0.0f) x = std::pow(std::abs(x), 0.45f) * 8.0f;
                            else         x = -std::pow(std::abs(x), 0.45f) * 8.0f;
                        }
                    }
                    else if (ampModelChoice == 2) // === MARSHALL JCM 900 ===
                    {
                        x = std::tanh(x * (0.85f + 19.0f * dynamicGain));
                        if (dynamicGain > 0.01f)
                        {
                            if (x > 0.0f) x = std::pow(std::abs(x), 0.43f) * 8.5f;
                            else         x = -std::pow(std::abs(x), 0.43f) * 8.5f;
                        }
                    }
                    else if (ampModelChoice == 3) // === ADHS CUSTOM ===
                    {
                        x = std::tanh(x * (0.8f + 22.0f * dynamicGain));
                        if (dynamicGain > 0.01f)
                        {
                            if (x > 0.0f) x = std::pow(std::abs(x), 0.35f) * 10.0f;
                            else         x = -std::pow(std::abs(x), 0.35f) * 10.0f;
                        }
                    }
                }

                // 2bis. Bloqueur de DC — retire le décalage continu laissé par les
                // courbes de saturation asymétriques (TS9 + modèles d'amplis)
                {
                    float dcOut = x - dcBlockerPrevIn[channel] + dcBlockerPole * dcBlockerPrevOut[channel];
                    dcBlockerPrevIn[channel] = x;
                    dcBlockerPrevOut[channel] = dcOut;
                    x = dcOut;
                }

                x *= volumeCompensation;

                // 3. Tone Stack — filtres shelf/peak professionnels, en cascade
                // (chaque bouton agit sur sa propre plage de frequence dediee)
                x = depthFilter[channel].processSample(x);
                x = bassFilter[channel].processSample(x);
                x = midFilter[channel].processSample(x);
                x = trebleFilter[channel].processSample(x);
                x = presenceFilter[channel].processSample(x);

                if (ampModelChoice != 4 && ampModelChoice != 5)
                {
                    x = std::tanh(x * 0.95f);
                }

                // 4. Master Volume
                channelData[sample] = x * smoothedMasterGain * 3.0f;
            }
        }

        // --- Redescend à la fréquence d'échantillonnage d'origine ---
        oversampling.processSamplesDown(block);
    } // fin du chemin analogique (else)

    // --- Mix disto/propre ---
    // A 100% (reglage par defaut) ce bloc ne fait rien : comportement identique
    // a avant. En-dessous, remelange une partie du signal sec capture plus haut.
    {
        float mixParam = apvts.getRawParameterValue("dist_mix")->load(); // 0..100
        float mixAmt = juce::jlimit(0.0f, 1.0f, mixParam / 100.0f);
        if (mixAmt < 0.999f)
        {
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            {
                auto* wet = buffer.getWritePointer(channel);
                auto* dry = dryBuffer.getReadPointer(channel);
                for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
                    wet[sample] = dry[sample] * (1.0f - mixAmt) + wet[sample] * mixAmt;
            }
        }
    }

    // Convolution IR
    if (irOn)
    {
        convolution.process(juce::dsp::ProcessContextReplacing<float>(block));

        for (int channel = 0; channel < totalNumInputChannels; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                channelData[sample] *= smoothedIrLevelGain;
            }
        }
    }

    // --- Largeur stéréo ---
    // A 100% (reglage par defaut) ce bloc ne fait rien : comportement identique
    // a avant. widthAmt=0 -> mono, 1 -> stereo d'origine, 2 -> tres large.
    {
        float widthParam = apvts.getRawParameterValue("stereo_width")->load(); // 0..200
        float widthAmt = widthParam / 100.0f;
        if (std::abs(widthAmt - 1.0f) > 0.001f)
            applyStereoWidth(buffer, widthAmt);
    }

    // --- Limiteur doux de sortie ---
    // N'intervient que si le signal dépasse le plafond (transparent sinon),
    // pour éviter un écrêtage numérique dur si un réglage pousse trop fort.
    {
        const float ceiling = 0.98f;
        for (int channel = 0; channel < totalNumOutputChannels; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float s = channelData[sample];
                if (std::abs(s) > ceiling)
                    channelData[sample] = ceiling * std::tanh(s / ceiling);
            }
        }
    }

    // VU-mètre de sortie : mesuré tout à la fin, signal final
    outputPeakLevel.store(buffer.getMagnitude(0, buffer.getNumSamples()));
}

//==============================================================================
// Chemin de traitement dedie a la NAM (Neural Amp Modeler).
// Volontairement SEPARE du chemin analogique surechantillonne : la NAM tourne
// au taux d'echantillonnage normal de l'hote (voir explication plus haut).
//==============================================================================
void ADHSAmplifierAudioProcessor::processNamPath(juce::AudioBuffer<float>& buffer)
{
    const int numChannels = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    // (gain d'entree et master : on utilise les versions lissees calculees une
    // fois par bloc dans processBlock, smoothedInputGain / smoothedMasterGain)

    bool  ts9On = apvts.getRawParameterValue("ts9_on")->load() > 0.5f;
    float ts9Drive = apvts.getRawParameterValue("ts9_drive")->load();
    float ts9Tone = apvts.getRawParameterValue("ts9_tone")->load();
    float ts9Level = apvts.getRawParameterValue("ts9_level")->load();
    float ts9DriveCoeff = 1.0f + (ts9Drive * 5.0f);
    float ts9ToneFilter = ts9Tone / 10.0f;
    float ts9LevelBoost = 0.1f + (ts9Level / 10.0f) * 6.0f;

    // 1. Gain d'entree (+ TS9 en option), au taux d'echantillonnage normal
    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);
        for (int sample = 0; sample < numSamples; ++sample)
        {
            float x = channelData[sample] * smoothedInputGain;

            if (ts9On)
            {
                ts9FilterState[channel] = ts9FilterState[channel] + 0.35f * (x - ts9FilterState[channel]);
                float ts9MidBoost = x + (x - ts9FilterState[channel]) * (0.5f + ts9ToneFilter * 1.5f);

                float drivenX = ts9MidBoost * ts9DriveCoeff;
                x = (drivenX > 0.0f) ? std::tanh(drivenX) : std::tanh(drivenX * 0.7f);
                x *= ts9LevelBoost;
            }

            channelData[sample] = x;
        }
    }

    // 2. Inference du modele NAM (verrouille pendant l'appel, au cas ou un
    // nouveau modele serait en train d'etre charge sur le thread message)
    {
        const juce::SpinLock::ScopedLockType lock(namModelLock);
        if (namModel != nullptr)
        {
            for (int channel = 0; channel < numChannels; ++channel)
            {
                auto* channelData = buffer.getWritePointer(channel);

                for (int s = 0; s < numSamples; ++s)
                    namBufferIn[static_cast<size_t>(s)] = static_cast<double>(channelData[s]);

                double* inPtr[1] = { namBufferIn.data() };
                double* outPtr[1] = { namBufferOut.data() };
                // NOTE : si le compilateur signale ici une erreur de type
                // (double* attendu vs float*, ou l'inverse), remplace "double"
                // par "float" dans namBufferIn/namBufferOut (declares dans
                // PluginProcessor.h) et dans ces 2 lignes — ca depend de
                // comment NAM_SAMPLE est defini dans ta version de la librairie.
                namModel->process(inPtr, outPtr, numSamples);

                for (int s = 0; s < numSamples; ++s)
                    channelData[s] = static_cast<float>(namBufferOut[static_cast<size_t>(s)]);
            }
        }
    }

    // 3. Bloqueur de DC (taux normal, pas de recalcul de coefficient necessaire
    // puisqu'on ne surechantillonne pas sur ce chemin)
    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);
        for (int sample = 0; sample < numSamples; ++sample)
        {
            float x = channelData[sample];
            float dcOut = x - dcBlockerPrevIn[channel] + 0.9995f * dcBlockerPrevOut[channel];
            dcBlockerPrevIn[channel] = x;
            dcBlockerPrevOut[channel] = dcOut;
            channelData[sample] = dcOut;
        }
    }

    // 4. Tone stack — memes filtres que le chemin analogique, mais recalcules
    // pour le taux d'echantillonnage NORMAL (pas de facteur de surechantillonnage ici)
    {
        float bassParam = apvts.getRawParameterValue("bass")->load();
        float midParam = apvts.getRawParameterValue("mid")->load();
        float trebleParam = apvts.getRawParameterValue("treble")->load();
        float presenceParam = apvts.getRawParameterValue("presence")->load();
        float depthParam = apvts.getRawParameterValue("depth")->load();

        float bassVal = (bassParam - 5.0f) / 5.0f;
        float midVal = (midParam - 5.0f) / 5.0f;
        float trebleVal = (trebleParam - 5.0f) / 5.0f;
        float presenceVal = (presenceParam - 5.0f) / 5.0f;
        float depthVal = (depthParam - 5.0f) / 5.0f;

        const double toneSampleRate = getSampleRate();
        auto dbToGain = [](float db) { return juce::Decibels::decibelsToGain(db); };

        auto depthCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(toneSampleRate, 80.0f, 0.707f, dbToGain(depthVal * 15.0f));
        auto bassCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(toneSampleRate, 150.0f, 0.707f, dbToGain(bassVal * 15.0f));
        auto midCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(toneSampleRate, 650.0f, 0.8f, dbToGain(midVal * 12.0f));
        auto trebleCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(toneSampleRate, 2800.0f, 0.707f, dbToGain(trebleVal * 15.0f));
        auto presenceCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(toneSampleRate, 5500.0f, 0.707f, dbToGain(presenceVal * 15.0f));

        for (int ch = 0; ch < 2; ++ch)
        {
            depthFilter[ch].coefficients = depthCoeffs;
            bassFilter[ch].coefficients = bassCoeffs;
            midFilter[ch].coefficients = midCoeffs;
            trebleFilter[ch].coefficients = trebleCoeffs;
            presenceFilter[ch].coefficients = presenceCoeffs;
        }

        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            for (int sample = 0; sample < numSamples; ++sample)
            {
                float x = channelData[sample];
                x = depthFilter[channel].processSample(x);
                x = bassFilter[channel].processSample(x);
                x = midFilter[channel].processSample(x);
                x = trebleFilter[channel].processSample(x);
                x = presenceFilter[channel].processSample(x);
                channelData[sample] = x;
            }
        }
    }

    // 5. Master Volume — pas de "*3.0f" ici : le niveau de sortie de la NAM est
    // deja calibre par l'entrainement du modele, contrairement aux modeles maison.
    // (gain lisse, calcule une fois par bloc dans processBlock)
    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);
        for (int sample = 0; sample < numSamples; ++sample)
            channelData[sample] *= smoothedMasterGain;
    }
}

bool ADHSAmplifierAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* ADHSAmplifierAudioProcessor::createEditor()
{
    return new ADHSAmplifierAudioProcessorEditor(*this);
}

void ADHSAmplifierAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());

    // Ajoute les mappings MIDI Learn dans le meme XML, sous un noeud a part
    {
        const juce::SpinLock::ScopedLockType lock(midiLearnLock);
        auto* midiNode = xml->createNewChildElement("MIDI_LEARN");
        for (auto& mapping : ccToParamId)
        {
            auto* entry = midiNode->createNewChildElement("MAP");
            entry->setAttribute("cc", mapping.first);
            entry->setAttribute("param", mapping.second);
        }
    }

    copyXmlToBinary(*xml, destData);
}

void ADHSAmplifierAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));

    if (xmlState != nullptr)
    {
        if (auto* midiNode = xmlState->getChildByName("MIDI_LEARN"))
        {
            const juce::SpinLock::ScopedLockType lock(midiLearnLock);
            ccToParamId.clear();
            for (auto* entry : midiNode->getChildIterator())
                if (entry->hasTagName("MAP"))
                    ccToParamId[entry->getIntAttribute("cc")] = entry->getStringAttribute("param");
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ADHSAmplifierAudioProcessor();
}
