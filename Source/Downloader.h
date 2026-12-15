#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

/**
    Descarga audio en un hilo aparte (el DAW nunca se traba).

    - YouTube / SoundCloud / Bandcamp → usa yt-dlp + ffmpeg
    - Link directo (.mp3, .wav, Drive, Dropbox…) → descarga nativa
*/
class Downloader : private juce::Thread
{
public:
    enum class Format { mp3, wav };

    struct Status
    {
        juce::String text { "Pegá un link y tocá DESCARGAR" };
        double progress = 0.0;   // 0..1, o -1 = indeterminado
        bool busy = false;
        bool error = false;
        int finishedCount = 0;   // sube cada vez que termina una descarga
        juce::File lastFile;
    };

    Downloader();
    ~Downloader() override;

    void setFolder (const juce::File& f);
    juce::File getFolder() const;

    void startDownload (const juce::String& url, Format format);
    void startInstallTools();
    void cancel();

    Status getStatus() const;

    juce::File findYtDlp() const;
    juce::File findFfmpeg() const;
    juce::File findFfprobe() const;
    juce::File getToolsDir() const;

    static bool isStreamingSite (const juce::String& url);
    static juce::String normaliseDirectLink (const juce::String& url);
    static bool isAudioFile (const juce::File& f);

private:
    enum class Job { none, download, install };

    void run() override;
    void runDirect (const juce::String& url, Format format);
    void runStreaming (const juce::String& url, Format format);
    void runInstall();

    bool downloadTo (const juce::URL& url, const juce::File& dest,
                     const juce::String& label, juce::String& error);
    bool runProcess (const juce::StringArray& args, juce::StringArray& lines,
                     bool parseYtDlpProgress);
    bool convertWithFfmpeg (const juce::File& in, const juce::File& out);
    juce::File newestAudioSince (juce::Time t) const;
    juce::File findExecutable (const juce::String& baseName) const;

    void setStatus (const juce::String& text, double progress);
    void finish (const juce::String& text, bool error, const juce::File& file = {});

    mutable juce::CriticalSection lock;
    Status status;
    juce::File folder;

    Job job = Job::none;
    juce::String jobUrl;
    Format jobFormat = Format::mp3;

    juce::CriticalSection processLock;
    juce::ChildProcess* runningProcess = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Downloader)
};
