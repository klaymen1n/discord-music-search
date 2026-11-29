#ifndef SOUNDCLOUD_LOADER_H
#define SOUNDCLOUD_LOADER_H
#include <shared_mutex>

#define CPPHTTPLIB_OPENSSL_SUPPORT
#include "httplib.h"

#include "json.hpp"

using nlohmann::json;
inline constexpr int TRACKS = 5;

struct Track{
    unsigned int id;
    std::string name;
    std::string artists;
    float duration;
    std::string besturl;
    std::string bitrate;
    std::string track_authorization;
};

class SoundCloudLoader
{

public:
    SoundCloudLoader();
    ~SoundCloudLoader() = default;
private:
    httplib::Client main_cli;
    std::string GetFrom(const std::string& url, httplib::Client& cli);
    void GetClientID(const std::string& old_id);

    mutable std::shared_mutex client_id_mutex_;
    std::string client_id;
    Track GetTrack(const unsigned int id);

public:
    std::vector<Track> SearchTracks(const std::string& name, int number);
    Track ParseTrack(const json& data);
    std::tuple<std::string, std::string> DownloadTrack(const unsigned int id);
};
#endif //SOUNDCLOUD_LOADER_H