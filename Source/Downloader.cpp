#include "Downloader.h"

using namespace juce;

namespace
{
   #if JUCE_WINDOWS
    const char* exeSuffix = ".exe";
    const char  pathSeparator = ';';
   #else
    const char* exeSuffix = "";
    const char  pathSeparator = ':';
   #endif

    String extensionForContentType (const String& type)
    {
        auto t = type.toLowerCase();
        if (t.contains ("mpeg") || t.contains ("mp3"))  return ".mp3";
        if (t.contains ("wav") || t.contains ("wave"))  return ".wav";
        if (t.contains ("flac"))                        return ".flac";
        if (t.contains ("aiff"))                        return ".aiff";
        if (t.contains ("ogg"))                         return ".ogg";
        if (t.contains ("aac"))                         return ".aac";
        if (t.contains ("mp4") || t.contains ("m4a"))   return ".m4a";
        return {};
    }

    String filenameFromContentDisposition (const String& cd)
    {
        if (cd.isEmpty())
            return {};

        // filename*=UTF-8''nombre%20del%20tema.mp3
        auto star = cd.indexOfIgnoreCase ("filename*=");
        if (star >= 0)
        {
            auto v = cd.substring (star + 10).upToFirstOccurrenceOf (";", false, false).trim();
            if (v.contains ("''"))
                v = v.fromFirstOccurrenceOf ("''", false, false);
            return URL::removeEscapeChars (v.unquoted());
        }

        auto plain = cd.indexOfIgnoreCase ("filename=");
        if (plain >= 0)
            return cd.substring (plain + 9).upToFirstOccurrenceOf (";", false, false).trim().unquoted();

        return {};
    }

    // "[download]  45.3% of 3.50MiB at 1.2MiB/s ETA 00:03" → 0.453
    double parsePercent (const String& line)
    {
        auto pct = line.indexOfChar ('%');
        if (pct <= 0)
            return -1.0;

        int start = pct;
        while (start > 0 && (CharacterFunctions::isDigit (line[start - 1]) || line[start - 1] == '.'))
            --start;

        if (start == pct)
            return -1.0;

        return jlimit (0.0, 1.0, line.substring (start, pct).getDoubleValue() / 100.0);
    }
}

//==============================================================================
Downloader::Downloader() : Thread ("PULL downloader")
{
    folder = File::getSpecialLocation (File::userMusicDirectory).getChildFile ("PULL");
}

Downloader::~Downloader()
{
    cancel();
    stopThread (5000);
}

void Downloader::setFolder (const File& f)
{
    const ScopedLock sl (lock);
    folder = f;
}

File Downloader::getFolder() const
{
    const ScopedLock sl (lock);
    return folder;
}

Downloader::Status Downloader::getStatus() const
{
    const ScopedLock sl (lock);
    return status;
}

void Downloader::setStatus (const String& text, double progress)
{
    const ScopedLock sl (lock);
    status.text = text;
    status.progress = progress;
}

void Downloader::finish (const String& text, bool error, const File& file)
{
    const ScopedLock sl (lock);
    status.text = text;
    status.error = error;
    status.busy = false;
    status.progress = error ? 0.0 : 1.0;
    if (! error)
    {
        status.lastFile = file;
        ++status.finishedCount;
    }
}

//==============================================================================
void Downloader::startDownload (const String& url, Format format)
{
    if (isThreadRunning() || url.trim().isEmpty())
        return;

    waitForThreadToExit (200);

    {
        const ScopedLock sl (lock);
        status.busy = true;
        status.error = false;
        status.progress = -1.0;
        status.text = "Arrancando...";
    }

    job = Job::download;
    jobUrl = url.trim();
    jobFormat = format;
    startThread();
}

void Downloader::startInstallTools()
{
    if (isThreadRunning())
        return;

    waitForThreadToExit (200);

    {
        const ScopedLock sl (lock);
        status.busy = true;
        status.error = false;
        status.progress = 0.0;
        status.text = "Instalando herramientas...";
    }

    job = Job::install;
    startThread();
}

void Downloader::cancel()
{
    signalThreadShouldExit();

    const ScopedLock sl (processLock);
    if (runningProcess != nullptr)
        runningProcess->kill();
}

void Downloader::run()
{
    if (job == Job::install)
    {
        runInstall();
    }
    else if (job == Job::download)
    {
        if (! getFolder().createDirectory())
        {
            finish ("No pude crear la carpeta de descargas", true);
            return;
        }

        if (isStreamingSite (jobUrl))
            runStreaming (jobUrl, jobFormat);
        else
            runDirect (jobUrl, jobFormat);
    }

    if (threadShouldExit())
        finish ("Cancelado", true);

    job = Job::none;
}

//==============================================================================
bool Downloader::isStreamingSite (const String& url)
{
    auto u = url.toLowerCase();
    for (auto* host : { "youtube.com", "youtu.be", "soundcloud.com", "bandcamp.com" })
        if (u.contains (host))
            return true;
    return false;
}

String Downloader::normaliseDirectLink (const String& url)
{
    auto u = url.trim();

    // Google Drive: /file/d/<ID>/view → descarga directa
    if (u.contains ("drive.google.com"))
    {
        String id;
        if (u.contains ("/file/d/"))
            id = u.fromFirstOccurrenceOf ("/file/d/", false, false).upToFirstOccurrenceOf ("/", false, false)
                  .upToFirstOccurrenceOf ("?", false, false);
        else if (u.contains ("id="))
            id = u.fromFirstOccurrenceOf ("id=", false, false).upToFirstOccurrenceOf ("&", false, false);

        if (id.isNotEmpty())
            return "https://drive.usercontent.google.com/download?export=download&confirm=t&id=" + id;
    }

    // Dropbox: dl=0 → dl=1
    if (u.contains ("dropbox.com"))
    {
        if (u.contains ("dl=0"))
            return u.replace ("dl=0", "dl=1");
        if (! u.contains ("dl=1"))
            return u + (u.contains ("?") ? "&dl=1" : "?dl=1");
    }

    return u;
}

bool Downloader::isAudioFile (const File& f)
{
    return f.hasFileExtension ("mp3;wav;flac;aif;aiff;ogg;m4a;aac;opus");
}

//==============================================================================
File Downloader::getToolsDir() const
{
    return File::getSpecialLocation (File::userApplicationDataDirectory)
               .getChildFile ("PULL").getChildFile ("bin");
}

File Downloader::findExecutable (const String& baseName) const
{
    const auto name = baseName + exeSuffix;

    auto local = getToolsDir().getChildFile (name);
    if (local.existsAsFile())
        return local;

    StringArray dirs;
    dirs.addTokens (SystemStats::getEnvironmentVariable ("PATH", {}), String::charToString (pathSeparator), {});

   #if JUCE_MAC
    // Los DAWs en Mac no heredan el PATH de la terminal
    dirs.addArray ({ "/opt/homebrew/bin", "/usr/local/bin", "/opt/local/bin" });
   #endif

    for (auto& d : dirs)
    {
        if (d.trim().isEmpty())
            continue;

        auto f = File::createFileWithoutCheckingPath (d.trim().unquoted()).getChildFile (name);
        if (f.existsAsFile())
            return f;
    }

    return {};
}

File Downloader::findYtDlp() const    { return findExecutable ("yt-dlp"); }
File Downloader::findFfmpeg() const   { return findExecutable ("ffmpeg"); }
File Downloader::findFfprobe() const  { return findExecutable ("ffprobe"); }

//==============================================================================
bool Downloader::downloadTo (const URL& url, const File& dest, const String& label, String& error)
{
    StringPairArray headers;
    int statusCode = 0;

    auto stream = url.createInputStream (URL::InputStreamOptions (URL::ParameterHandling::inAddress)
                                             .withConnectionTimeoutMs (20000)
                                             .withNumRedirectsToFollow (10)
                                             .withResponseHeaders (&headers)
                                             .withStatusCode (&statusCode));

    if (stream == nullptr || statusCode >= 400)
    {
        error = "No se pudo conectar" + (statusCode >= 400 ? " (error " + String (statusCode) + ")" : String());
        return false;
    }

    auto tmp = dest.getSiblingFile (dest.getFileName() + ".part");
    tmp.deleteFile();

    {
        FileOutputStream out (tmp);
        if (! out.openedOk())
        {
            error = "No pude escribir en la carpeta";
            return false;
        }

        const auto total = stream->getTotalLength();
        int64 done = 0;
        HeapBlock<char> buffer (65536);

        while (! stream->isExhausted())
        {
            if (threadShouldExit())
            {
                out.flush();
                tmp.deleteFile();
                return false;
            }

            auto n = stream->read (buffer, 65536);
            if (n <= 0)
                break;

            out.write (buffer, (size_t) n);
            done += n;

            if (total > 0)
                setStatus (label + " " + String (roundToInt (100.0 * (double) done / (double) total)) + "%",
                           (double) done / (double) total);
            else
                setStatus (label + " " + File::descriptionOfSizeInBytes (done), -1.0);
        }
    }

    if (tmp.getSize() == 0)
    {
        tmp.deleteFile();
        error = "La descarga vino vacia";
        return false;
    }

    dest.deleteFile();
    return tmp.moveFileTo (dest);
}

void Downloader::runDirect (const String& rawUrl, Format format)
{
    const URL url (normaliseDirectLink (rawUrl));

    if (! url.isWellFormed())
    {
        finish ("Ese link no parece valido", true);
        return;
    }

    setStatus ("Conectando...", -1.0);

    // Primero pido solo los headers para saber nombre y tipo
    StringPairArray headers;
    int statusCode = 0;
    {
        auto probe = url.createInputStream (URL::InputStreamOptions (URL::ParameterHandling::inAddress)
                                                .withConnectionTimeoutMs (20000)
                                                .withNumRedirectsToFollow (10)
                                                .withResponseHeaders (&headers)
                                                .withStatusCode (&statusCode));
        if (probe == nullptr || statusCode >= 400)
        {
            finish ("No se pudo abrir el link" + (statusCode >= 400 ? " (error " + String (statusCode) + ")" : String()), true);
            return;
        }
    }

    const auto contentType = headers.getValue ("Content-Type", {});
    if (contentType.containsIgnoreCase ("text/html"))
    {
        finish ("Ese link abre una pagina, no un archivo de audio. Usa el link directo de descarga.", true);
        return;
    }

    auto name = filenameFromContentDisposition (headers.getValue ("Content-Disposition", {}));
    if (name.isEmpty())
        name = URL::removeEscapeChars (url.getFileName().upToFirstOccurrenceOf ("?", false, false));

    name = File::createLegalFileName (name);
    auto stem = File::createFileWithoutCheckingPath (name).getFileNameWithoutExtension();
    auto ext  = File::createFileWithoutCheckingPath (name).getFileExtension().toLowerCase();

    if (stem.isEmpty() || stem == "download" || stem == "uc")
        stem = "audio " + Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S");

    if (! isAudioFile (File::createFileWithoutCheckingPath ("x" + ext)))
        ext = extensionForContentType (contentType);

    if (ext.isEmpty())
        ext = ".mp3";

    auto dest = getFolder().getNonexistentChildFile (stem, ext, false);

    String error;
    if (! downloadTo (url, dest, "Descargando", error))
    {
        if (! threadShouldExit())
            finish (error, true);
        return;
    }

    // Convertir si pediste otro formato
    const String wanted = format == Format::wav ? ".wav" : ".mp3";
    if (ext != wanted)
    {
        if (findFfmpeg().existsAsFile())
        {
            setStatus ("Convirtiendo a " + wanted.substring (1).toUpperCase() + "...", -1.0);
            auto converted = getFolder().getNonexistentChildFile (stem, wanted, false);
            if (convertWithFfmpeg (dest, converted))
            {
                dest.deleteFile();
                finish ("Listo: " + converted.getFileName(), false, converted);
                return;
            }
        }

        finish ("Listo (quedo en " + ext.substring (1).toUpperCase() + "; instala herramientas para convertir): "
                    + dest.getFileName(), false, dest);
        return;
    }

    finish ("Listo: " + dest.getFileName(), false, dest);
}

bool Downloader::convertWithFfmpeg (const File& in, const File& out)
{
    StringArray args { findFfmpeg().getFullPathName(), "-y", "-hide_banner", "-loglevel", "error",
                       "-i", in.getFullPathName(), "-vn" };

    if (out.hasFileExtension ("wav"))
        args.addArray ({ "-c:a", "pcm_s24le" });
    else
        args.addArray ({ "-c:a", "libmp3lame", "-q:a", "0" });

    args.add (out.getFullPathName());

    StringArray lines;
    return runProcess (args, lines, false) && out.existsAsFile() && out.getSize() > 0;
}

//==============================================================================
void Downloader::runStreaming (const String& url, Format format)
{
    const auto ytdlp  = findYtDlp();
    const auto ffmpeg = findFfmpeg();

    if (! ytdlp.existsAsFile() || ! ffmpeg.existsAsFile())
    {
        finish ("Faltan herramientas (yt-dlp / ffmpeg). Toca INSTALAR HERRAMIENTAS.", true);
        return;
    }

    setStatus ("Buscando el tema...", -1.0);

    const auto startTime = Time::getCurrentTime() - RelativeTime::seconds (2);
    const auto outTemplate = getFolder().getFullPathName() + File::getSeparatorString() + "%(title)s.%(ext)s";

    StringArray args { ytdlp.getFullPathName(),
                       "--no-playlist",
                       "--newline",
                       "--progress",
                       "--windows-filenames",
                       "-x",
                       "--audio-format", format == Format::wav ? "wav" : "mp3",
                       "--audio-quality", "0",
                       "--ffmpeg-location", ffmpeg.getParentDirectory().getFullPathName(),
                       "-o", outTemplate,
                       "--print", "after_move:filepath",
                       url };

    StringArray lines;
    const bool ok = runProcess (args, lines, true);

    if (threadShouldExit())
        return;

    // Busco el archivo final: primero lo que imprimio yt-dlp, si no el mas nuevo de la carpeta
    File result;
    for (int i = lines.size(); --i >= 0;)
    {
        auto f = File::createFileWithoutCheckingPath (lines[i].trim());
        if (File::isAbsolutePath (lines[i].trim()) && f.existsAsFile() && isAudioFile (f))
        {
            result = f;
            break;
        }
    }

    if (! result.existsAsFile())
        result = newestAudioSince (startTime);

    if (ok && result.existsAsFile())
    {
        finish ("Listo: " + result.getFileName(), false, result);
        return;
    }

    String err = "No se pudo descargar";
    for (auto& l : lines)
        if (l.startsWith ("ERROR"))
            err = l.fromFirstOccurrenceOf ("ERROR:", false, false).trim();

    finish (err.substring (0, 160), true);
}

File Downloader::newestAudioSince (Time t) const
{
    File best;
    for (auto& f : getFolder().findChildFiles (File::findFiles, false))
        if (isAudioFile (f) && f.getLastModificationTime() >= t
             && (! best.exists() || f.getLastModificationTime() > best.getLastModificationTime()))
            best = f;
    return best;
}

bool Downloader::runProcess (const StringArray& args, StringArray& lines, bool parseYtDlp)
{
    ChildProcess proc;
    if (! proc.start (args, ChildProcess::wantStdOut | ChildProcess::wantStdErr))
        return false;

    {
        const ScopedLock sl (processLock);
        runningProcess = &proc;
    }

    std::string pending;

    auto handleLine = [&] (const std::string& raw)
    {
        auto line = String::fromUTF8 (raw.data(), (int) raw.size()).trim();
        if (line.isEmpty())
            return;

        lines.add (line);

        if (! parseYtDlp)
            return;

        if (line.startsWith ("[download]"))
        {
            auto p = parsePercent (line);
            if (p >= 0.0)
                setStatus ("Descargando " + String (roundToInt (p * 100.0)) + "%", p * 0.9);
        }
        else if (line.startsWith ("[ExtractAudio]"))
        {
            setStatus ("Convirtiendo...", -1.0);
        }
    };

    char buffer[2048];

    for (;;)
    {
        if (threadShouldExit())
        {
            proc.kill();
            break;
        }

        auto n = proc.readProcessOutput (buffer, sizeof (buffer));

        if (n > 0)
        {
            pending.append (buffer, (size_t) n);

            size_t pos;
            while ((pos = pending.find_first_of ("\r\n")) != std::string::npos)
            {
                handleLine (pending.substr (0, pos));
                pending.erase (0, pos + 1);
            }
        }
        else if (! proc.isRunning())
        {
            break;
        }
        else
        {
            Thread::sleep (20);
        }
    }

    handleLine (pending);

    {
        const ScopedLock sl (processLock);
        runningProcess = nullptr;
    }

    proc.waitForProcessToFinish (2000);
    return ! threadShouldExit() && proc.getExitCode() == 0;
}

//==============================================================================
void Downloader::runInstall()
{
    auto dir = getToolsDir();
    if (! dir.createDirectory())
    {
        finish ("No pude crear la carpeta de herramientas", true);
        return;
    }

    String error;

   #if JUCE_WINDOWS
    const URL ytUrl ("https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe");
    const URL ffUrl ("https://github.com/yt-dlp/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip");
    const auto ytDest = dir.getChildFile ("yt-dlp.exe");
   #elif JUCE_MAC
    const URL ytUrl ("https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp_macos");
    const auto ytDest = dir.getChildFile ("yt-dlp");
   #else
    const URL ytUrl ("https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp_linux");
    const auto ytDest = dir.getChildFile ("yt-dlp");
   #endif

    // 1) yt-dlp
    if (! downloadTo (ytUrl, ytDest, "Bajando yt-dlp", error))
    {
        if (! threadShouldExit())
            finish ("yt-dlp: " + error, true);
        return;
    }
    ytDest.setExecutePermission (true);

    // 2) ffmpeg + ffprobe
    auto extractFromZip = [&] (const File& zipFile, const StringArray& wanted) -> bool
    {
        ZipFile zip (zipFile);
        int found = 0;

        for (int i = 0; i < zip.getNumEntries(); ++i)
        {
            auto* entry = zip.getEntry (i);
            auto fileName = entry->filename.fromLastOccurrenceOf ("/", false, false);

            if (! wanted.contains (fileName))
                continue;

            std::unique_ptr<InputStream> in (zip.createStreamForEntry (i));
            if (in == nullptr)
                continue;

            auto target = dir.getChildFile (fileName);
            target.deleteFile();
            FileOutputStream out (target);
            if (! out.openedOk())
                continue;

            out.writeFromInputStream (*in, -1);
            out.flush();
            target.setExecutePermission (true);
            ++found;
        }

        return found == wanted.size();
    };

   #if JUCE_WINDOWS
    if (! findFfmpeg().existsAsFile() || ! findFfprobe().existsAsFile())
    {
        auto zipFile = dir.getChildFile ("ffmpeg.zip");
        if (! downloadTo (ffUrl, zipFile, "Bajando ffmpeg", error))
        {
            if (! threadShouldExit())
                finish ("ffmpeg: " + error, true);
            return;
        }

        setStatus ("Descomprimiendo ffmpeg...", -1.0);
        const bool ok = extractFromZip (zipFile, { "ffmpeg.exe", "ffprobe.exe" });
        zipFile.deleteFile();

        if (! ok)
        {
            finish ("No pude descomprimir ffmpeg", true);
            return;
        }
    }
   #elif JUCE_MAC
    for (auto* tool : { "ffmpeg", "ffprobe" })
    {
        if (findExecutable (tool).existsAsFile())
            continue;

        auto zipFile = dir.getChildFile (String (tool) + ".zip");
        if (! downloadTo (URL ("https://evermeet.cx/ffmpeg/getrelease/" + String (tool) + "/zip"),
                          zipFile, "Bajando " + String (tool), error))
        {
            if (! threadShouldExit())
                finish (String (tool) + ": " + error + " (alternativa: brew install ffmpeg)", true);
            return;
        }

        const bool ok = extractFromZip (zipFile, { tool });
        zipFile.deleteFile();

        if (! ok)
        {
            finish ("No pude descomprimir " + String (tool), true);
            return;
        }
    }

    // Que macOS no bloquee los binarios bajados
    StringArray lines;
    runProcess ({ "/usr/bin/xattr", "-dr", "com.apple.quarantine", dir.getFullPathName() }, lines, false);
   #endif

    if (findYtDlp().existsAsFile() && findFfmpeg().existsAsFile())
        finish ("Herramientas instaladas. Ya podes bajar de YouTube y SoundCloud.", false);
    else
        finish ("Falto instalar ffmpeg", true);
}
