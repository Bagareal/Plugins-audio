#include "Updater.h"
#include <juce_cryptography/juce_cryptography.h>
#include <juce_data_structures/juce_data_structures.h>

namespace updater
{
juce::String currentVersion() { return BAGAREAL_PLUGIN_VERSION; }

juce::String tagPrefix() { return juce::String (BAGAREAL_PLUGIN_ID) + "-v"; }

static juce::Array<int> versionParts (juce::String v)
{
    v = v.trim();
    if (v.startsWithIgnoreCase ("v"))
        v = v.substring (1);
    v = v.upToFirstOccurrenceOf ("-", false, false).upToFirstOccurrenceOf ("+", false, false);

    juce::Array<int> parts;
    for (auto& p : juce::StringArray::fromTokens (v, ".", {}))
        parts.add (p.getIntValue());
    while (parts.size() < 3)
        parts.add (0);
    return parts;
}

int compareVersions (const juce::String& a, const juce::String& b)
{
    const auto pa = versionParts (a), pb = versionParts (b);
    for (int i = 0; i < std::max (pa.size(), pb.size()); ++i)
    {
        const int x = i < pa.size() ? pa[i] : 0, y = i < pb.size() ? pb[i] : 0;
        if (x != y)
            return x < y ? -1 : 1;
    }
    return 0;
}

bool isNewer (const juce::String& candidate, const juce::String& current)
{
    return compareVersions (candidate, current) > 0;
}

juce::String platformSuffix()
{
   #if JUCE_MAC
    return "macos.pkg";
   #elif JUCE_WINDOWS
    return "windows-setup.exe";
   #else
    return "linux-x64.tar.gz";
   #endif
}

bool isTrustedDownloadUrl (const juce::String& url)
{
    return url.toLowerCase().startsWith ("https://github.com/bagareal/plugins-audio/releases/download/");
}

Release parseLatestRelease (const juce::String& json, const juce::String& prefix, const juce::String& suffix)
{
    Release best;
    const auto root = juce::JSON::parse (json);
    auto* list = root.getArray();
    if (list == nullptr)
        return best;

    for (auto& item : *list)
    {
        if (! item.isObject() || (bool) item.getProperty ("draft", false) || (bool) item.getProperty ("prerelease", false))
            continue;

        const auto tag = item.getProperty ("tag_name", {}).toString();
        if (! tag.startsWithIgnoreCase (prefix))
            continue;

        const auto version = tag.substring (prefix.length());
        if (version.isEmpty() || (best.valid && ! isNewer (version, best.version)))
            continue;

        Release r;
        r.version = version;
        r.pageUrl = item.getProperty ("html_url", {}).toString();
        if (! r.pageUrl.toLowerCase().startsWith ("https://github.com/bagareal/plugins-audio/"))
            r.pageUrl = releasesPage;

        if (auto* assets = item.getProperty ("assets", {}).getArray())
            for (auto& a : *assets)
            {
                const auto name = a.getProperty ("name", {}).toString();
                const auto url = a.getProperty ("browser_download_url", {}).toString();
                if (name.endsWith (suffix) && isTrustedDownloadUrl (url))
                {
                    r.assetName = name;
                    r.assetUrl = url;
                    r.sha256 = a.getProperty ("digest", {}).toString().fromFirstOccurrenceOf ("sha256:", false, true).trim().toLowerCase();
                    break;
                }
            }

        r.valid = true;
        best = r;
    }

    return best;
}

bool networkSupported()
{
   #if JUCE_LINUX && ! JUCE_USE_CURL
    return false;
   #else
    return true;
   #endif
}

bool canInstallDirectly()
{
   #if JUCE_MAC || JUCE_WINDOWS
    return true;
   #else
    return false;
   #endif
}

static juce::PropertiesFile::Options settingsOptions()
{
    juce::PropertiesFile::Options o;
    o.applicationName = BAGAREAL_PLUGIN_NAME;
    o.folderName = "Bagareal";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    o.commonToAllUsers = false;
    return o;
}

bool autoCheckEnabled()
{
    juce::PropertiesFile file (settingsOptions());
    return file.getBoolValue ("checkForUpdates", true);
}

void setAutoCheckEnabled (bool enabled)
{
    juce::PropertiesFile file (settingsOptions());
    file.setValue ("checkForUpdates", enabled);
    file.saveIfNeeded();
}

//==============================================================================
namespace
{
struct Cache
{
    juce::CriticalSection lock;
    bool have = false;
    Release release;
    juce::int64 time = 0;
};

Cache& cache()
{
    static Cache c;
    return c;
}

constexpr juce::int64 cacheMs = 6 * 60 * 60 * 1000;
}

Checker::Checker() : juce::Thread (juce::String (BAGAREAL_PLUGIN_NAME) + " update check") {}

Checker::~Checker()
{
    {
        const juce::ScopedLock sl (lock);
        pending = nullptr;
        if (current != nullptr)
            current->cancel();
    }
    stopThread (3000);
}

void Checker::check (bool force, Callback callback)
{
    if (! networkSupported())
    {
        juce::MessageManager::callAsync ([callback] { callback (false, {}); });
        return;
    }

    if (! force)
    {
        auto& c = cache();
        const juce::ScopedLock sl (c.lock);
        if (c.have && juce::Time::currentTimeMillis() - c.time < cacheMs)
        {
            const auto release = c.release;
            juce::MessageManager::callAsync ([callback, release] { callback (true, release); });
            return;
        }
    }

    {
        const juce::ScopedLock sl (lock);
        pending = std::move (callback);
    }
    if (! isThreadRunning())
        startThread();
}

void Checker::run()
{
    bool ok = false;
    Release release;

    {
        juce::WebInputStream web (juce::URL (juce::String ("https://api.github.com/repos/") + repository + "/releases?per_page=100"), false);
        web.withExtraHeaders ("Accept: application/vnd.github+json\r\nUser-Agent: " + juce::String (BAGAREAL_PLUGIN_ID) + "/" + currentVersion())
           .withConnectionTimeout (6000)
           .withNumRedirectsToFollow (4);
        {
            const juce::ScopedLock sl (lock);
            current = &web;
        }

        if (! threadShouldExit() && web.connect (nullptr) && web.getStatusCode() == 200)
        {
            release = parseLatestRelease (web.readEntireStreamAsString(), tagPrefix(), platformSuffix());
            ok = release.valid;
        }

        const juce::ScopedLock sl (lock);
        current = nullptr;
    }

    if (ok)
    {
        auto& c = cache();
        const juce::ScopedLock sl (c.lock);
        c.have = true;
        c.release = release;
        c.time = juce::Time::currentTimeMillis();
    }

    Callback cb;
    {
        const juce::ScopedLock sl (lock);
        cb = std::move (pending);
        pending = nullptr;
    }
    if (cb && ! threadShouldExit())
        juce::MessageManager::callAsync ([cb, ok, release] { cb (ok, release); });
}

//==============================================================================
Downloader::Downloader() : alive (std::make_shared<std::atomic<bool>> (true)) {}

Downloader::~Downloader()
{
    alive->store (false);
    task.reset(); // cancels a running download
}

void Downloader::start (const Release& r, std::function<void (float)> onProgress, std::function<void (Result)> onDone)
{
    progressCallback = std::move (onProgress);
    doneCallback = std::move (onDone);
    release = r;

    auto fail = [this] (const juce::String& message)
    {
        auto cb = doneCallback;
        auto alivePtr = alive;
        juce::MessageManager::callAsync ([cb, alivePtr, message]
        {
            if (alivePtr->load() && cb)
                cb ({ false, {}, message });
        });
    };

    if (! isTrustedDownloadUrl (r.assetUrl) || r.assetName.isEmpty())
    {
        fail ("There is no installer for this system in the release.");
        return;
    }

    auto folder = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads");
    if (! folder.isDirectory())
        folder = juce::File::getSpecialLocation (juce::File::tempDirectory);
    target = folder.getChildFile (juce::File::createLegalFileName (r.assetName));
    target.deleteFile();

    task = juce::URL (r.assetUrl).downloadToFile (target, juce::URL::DownloadTaskOptions().withListener (this));
    if (task == nullptr)
        fail ("The download could not be started.");
}

void Downloader::progress (juce::URL::DownloadTask*, juce::int64 done, juce::int64 total)
{
    auto cb = progressCallback;
    auto alivePtr = alive;
    const float fraction = total > 0 ? (float) ((double) done / (double) total) : 0.0f;
    juce::MessageManager::callAsync ([cb, alivePtr, fraction]
    {
        if (alivePtr->load() && cb)
            cb (fraction);
    });
}

void Downloader::finished (juce::URL::DownloadTask*, bool success)
{
    auto cb = doneCallback;
    auto alivePtr = alive;
    auto file = target;
    auto expected = release.sha256;

    juce::MessageManager::callAsync ([this, cb, alivePtr, file, expected, success]
    {
        if (! alivePtr->load())
            return;

        task.reset();
        Result result;
        result.file = file;

        if (! success || ! file.existsAsFile() || file.getSize() == 0)
        {
            file.deleteFile();
            result.error = "The download did not complete.";
        }
        else if (expected.isNotEmpty() && juce::SHA256 (file).toHexString().toLowerCase() != expected)
        {
            file.deleteFile();
            result.error = "The downloaded file did not match the checksum published by GitHub, so it was deleted.";
        }
        else
            result.ok = true;

        if (cb)
            cb (result);
    });
}
} // namespace updater
