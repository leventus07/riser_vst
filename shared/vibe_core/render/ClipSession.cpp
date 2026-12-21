namespace vibe
{

namespace StateIds
{
    static const juce::Identifier take       { "take" };
    static const juce::Identifier selStart   { "selectionStart" };
    static const juce::Identifier selEnd     { "selectionEnd" };
    static const juce::Identifier inputOpen  { "inputOpen" };
}

ClipSession::ClipSession (juce::String name, RenderFunction fn, const CaptureEngine::Settings& captureSettings)
    : juce::Thread (name + " render"),
      pluginName (std::move (name)),
      renderFunction (std::move (fn)),
      capture (captureSettings),
      exporter (pluginName)
{
    startThread (juce::Thread::Priority::normal);
}

ClipSession::~ClipSession()
{
    stopThread (4000);
}

//==============================================================================
void ClipSession::prepare (double sampleRate)
{
    hostSampleRate.store (sampleRate);
    capture.prepare (sampleRate);
    preview.prepare (sampleRate);
}

void ClipSession::processBlock (juce::AudioBuffer<float>& buffer, int numInputChannels, juce::AudioPlayHead* playHead) noexcept
{
    int playing = -1;

    if (playHead != nullptr)
    {
        if (const auto pos = playHead->getPosition())
        {
            playing = pos->getIsPlaying() ? 1 : 0;

            if (const auto hostBpm = pos->getBpm())
            {
                if (*hostBpm > 1.0 && std::abs (*hostBpm - bpm.load()) > 0.01)
                {
                    bpm.store (*hostBpm);
                    requestRender();
                }

                hostTempoKnown.store (true);
            }
        }
    }

    const int numIn = juce::jmin (numInputChannels, buffer.getNumChannels());
    if (numIn > 0)
        capture.process (buffer.getArrayOfReadPointers(), numIn, buffer.getNumSamples(), playing);

    preview.process (buffer, buffer.getNumSamples());
}

//==============================================================================
void ClipSession::setTake (std::shared_ptr<Take> newTake, const Selection* selectionToUse)
{
    if (newTake != nullptr && newTake->isEmpty())
        newTake = nullptr;

    std::vector<double> starts, ends;
    Selection sel;

    if (newTake != nullptr)
    {
        SyllableDetector::snapPoints (*newTake, starts, ends);
        sel = selectionToUse != nullptr ? selectionToUse->clamped (0.0)
                                        : SyllableDetector::defaultSelection (*newTake);
    }

    {
        const juce::ScopedLock sl (stateLock);
        take = newTake;
        selection = sel;
        snapStarts = std::move (starts);
        snapEnds = std::move (ends);

        if (newTake == nullptr)
        {
            result.reset();
            encodedTake.reset();
            encodedTakeId = -1;
        }
    }

    ++takeRevision;
    ++selectionRevision;

    if (newTake == nullptr)
    {
        ++resultRevision;
        preview.stop();
        preview.setBuffer (PreviewPlayer::Source::fx, nullptr, 0.0);
        preview.setBuffer (PreviewPlayer::Source::raw, nullptr, 0.0);
        preview.setBuffer (PreviewPlayer::Source::custom, nullptr, 0.0);
        return;
    }

    updateRawPreview();
    requestRender();
}

void ClipSession::clearTake()
{
    setTake (nullptr);
}

bool ClipSession::loadAudioFile (const juce::File& file, juce::String& errorMessage)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        errorMessage = "Can't read this file: " + file.getFileName();
        return false;
    }

    const auto maxLen = (juce::int64) std::ceil (capture.getMaxSeconds() * reader->sampleRate);
    const int length = (int) juce::jmin (reader->lengthInSamples, maxLen);

    if (length <= 0 || reader->sampleRate <= 0.0)
    {
        errorMessage = "The file is empty: " + file.getFileName();
        return false;
    }

    juce::AudioBuffer<float> buffer ((int) juce::jlimit (1u, 2u, reader->numChannels), length);
    reader->read (&buffer, 0, length, 0, true, true);

    setTake (Take::fromBuffer (buffer, length, reader->sampleRate));

    if (reader->lengthInSamples > maxLen)
        errorMessage = "Only the first " + juce::String (capture.getMaxSeconds(), 0) + " s were loaded.";

    return true;
}

TakePtr ClipSession::getTake() const
{
    const juce::ScopedLock sl (stateLock);
    return take;
}

Selection ClipSession::getSelection() const
{
    const juce::ScopedLock sl (stateLock);
    return selection;
}

void ClipSession::setSelection (Selection newSelection)
{
    newSelection = newSelection.clamped (0.0);

    {
        const juce::ScopedLock sl (stateLock);
        if (newSelection == selection)
            return;

        selection = newSelection;
    }

    ++selectionRevision;
    updateRawPreview();
    requestRender();
}

void ClipSession::resetSelection()
{
    if (auto t = getTake())
        setSelection (SyllableDetector::defaultSelection (*t));
}

void ClipSession::getSnapPoints (std::vector<double>& starts, std::vector<double>& ends) const
{
    const juce::ScopedLock sl (stateLock);
    starts = snapStarts;
    ends = snapEnds;
}

std::shared_ptr<const RenderOutput> ClipSession::getResult() const
{
    const juce::ScopedLock sl (stateLock);
    return result;
}

void ClipSession::updateRawPreview()
{
    TakePtr t;
    Selection sel;

    {
        const juce::ScopedLock sl (stateLock);
        t = take;
        sel = selection;
    }

    if (t == nullptr)
        return;

    const auto range = sel.toSamples (t->getNumSamples());
    auto raw = std::make_unique<juce::AudioBuffer<float>> (2, juce::jmax (1, range.getLength()));
    raw->clear();

    for (int ch = 0; ch < 2; ++ch)
        raw->copyFrom (ch, 0, t->audio, ch, range.getStart(), range.getLength());

    preview.setBuffer (PreviewPlayer::Source::raw, std::move (raw), t->sampleRate);
}

void ClipSession::listen (PreviewPlayer::Source source)
{
    if (source == PreviewPlayer::Source::none || preview.getPlayingSource() == source)
        preview.stop();
    else
        preview.play (source);
}

void ClipSession::playBuffer (std::unique_ptr<juce::AudioBuffer<float>> buffer, double sampleRate)
{
    if (buffer == nullptr || buffer->getNumSamples() < 2 || sampleRate <= 0.0)
        return;

    preview.setBuffer (PreviewPlayer::Source::custom, std::move (buffer), sampleRate);
    preview.play (PreviewPlayer::Source::custom);
}

//==============================================================================
juce::File ClipSession::exportResult()
{
    auto r = getResult();
    if (r == nullptr || r->audio.getNumSamples() == 0)
        return {};

    if (r->revision == exportedRevision && exportedFile.existsAsFile())
        return exportedFile;

    auto file = exporter.writeClip (r->audio, r->sampleRate, r->fileDescription);

    if (file.existsAsFile())
    {
        exportedFile = file;
        exportedRevision = r->revision;
    }

    return file;
}

//==============================================================================
void ClipSession::run()
{
    while (! threadShouldExit())
    {
        wait (15);

        if (auto newTake = capture.popFinishedTake())
            setTake (newTake);

        // Keep a compressed copy of the take ready for saving the project.
        TakePtr t;
        {
            const juce::ScopedLock sl (stateLock);
            if (take != nullptr && take->id != encodedTakeId)
                t = take;
        }

        if (t != nullptr)
        {
            auto block = TakeSerializer::encode (*t);
            const juce::ScopedLock sl (stateLock);
            if (take == t)
            {
                encodedTake = std::move (block);
                encodedTakeId = t->id;
            }
        }

        if (renderRequested.exchange (false))
            doRender();
    }
}

void ClipSession::doRender()
{
    RenderInput input;
    {
        const juce::ScopedLock sl (stateLock);
        input.take = take;
        input.selection = selection;
    }
    input.bpm = bpm.load();

    if (input.take == nullptr || renderFunction == nullptr)
        return;

    rendering.store (true);

    const AbortCheck shouldAbort = [this] { return threadShouldExit() || renderRequested.load(); };
    std::unique_ptr<RenderOutput> output;

    try
    {
        output = renderFunction (input, shouldAbort);
    }
    catch (const std::exception& e)
    {
        juce::ignoreUnused (e);
        jassertfalse;
        output.reset();
    }

    if (output != nullptr && output->audio.getNumSamples() > 0 && Shaping::isFinite (output->audio))
    {
        output->revision = resultRevision.load() + 1;
        auto previewCopy = std::make_unique<juce::AudioBuffer<float>> (output->audio);
        const double sr = output->sampleRate;
        bool accepted = false;

        {
            const juce::ScopedLock sl (stateLock);
            if (take == input.take)
            {
                result = std::shared_ptr<const RenderOutput> (std::move (output));
                accepted = true;
            }
        }

        if (accepted)
        {
            preview.setBuffer (PreviewPlayer::Source::fx, std::move (previewCopy), sr);
            ++resultRevision;
        }
    }

    rendering.store (false);
}

bool ClipSession::waitForRender (int timeoutMs)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;

    while (juce::Time::getMillisecondCounter() < end)
    {
        if (! isRendering())
            return true;

        juce::Thread::sleep (5);
    }

    return false;
}

//==============================================================================
void ClipSession::writeState (juce::ValueTree& tree)
{
    TakePtr t;
    Selection sel;
    juce::MemoryBlock block;

    {
        const juce::ScopedLock sl (stateLock);
        t = take;
        sel = selection;
        if (t != nullptr && encodedTakeId == t->id)
            block = encodedTake;
    }

    if (t != nullptr && block.getSize() == 0)
        block = TakeSerializer::encode (*t);

    if (block.getSize() > 0)
        tree.setProperty (StateIds::take, juce::var (block), nullptr);
    else
        tree.removeProperty (StateIds::take, nullptr);

    tree.setProperty (StateIds::selStart, sel.start, nullptr);
    tree.setProperty (StateIds::selEnd, sel.end, nullptr);
    tree.setProperty (StateIds::inputOpen, capture.isInputOpen(), nullptr);
}

void ClipSession::readState (const juce::ValueTree& tree)
{
    capture.setInputOpen ((bool) tree.getProperty (StateIds::inputOpen, true));

    std::shared_ptr<Take> restored;
    if (const auto* block = tree.getProperty (StateIds::take).getBinaryData())
        restored = TakeSerializer::decode (*block);

    if (restored == nullptr)
    {
        clearTake();
        return;
    }

    Selection sel { (double) tree.getProperty (StateIds::selStart, 0.0),
                    (double) tree.getProperty (StateIds::selEnd, 1.0) };
    setTake (restored, &sel);
}

} // namespace vibe
