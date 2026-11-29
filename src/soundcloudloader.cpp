#include <iostream>
#include <string>
#include <string_view>
#include <array>
#include <vector>
#include <regex>
#include <cstdlib>
#include <print>
#include "soundcloudloader.h"

SoundCloudLoader::SoundCloudLoader()
    : main_cli("https://soundcloud.com/")
{
    main_cli.set_follow_location(true);
    main_cli.set_connection_timeout(5, 0);
    main_cli.set_read_timeout(10, 0);
    main_cli.set_default_headers({
        {"User-Agent", "Mozilla/5.0 (Linux x86_64; en-US) AppleWebKit/536.46 (KHTML, like Gecko) Chrome/54.0.2770.106 Safari/537"}
    });
    GetClientID("");
}

std::string SoundCloudLoader::GetFrom(const std::string& url, httplib::Client& cli)
{
    for(int retries = 0; retries < 3; ++retries) {
        auto res = cli.Get(url);
        if (res && res->status == 200) {
            return res->body;
        }
        else if(res) {
            std::println("Error! URL: {}, Status: {}", url, res->status);
            return "";
        }
        std::println("No response, retrying");
    }
    std::println("Critical error no resoponse");
    return("");
}

void SoundCloudLoader::GetClientID(const std::string& old_id)
{
    std::unique_lock lock(client_id_mutex_);
    if(!old_id.empty() && client_id != old_id)
        return;
    std::string main_page = GetFrom("/", main_cli);
    std::regex scripts_re(R"(https://a-v2\.sndcdn.com/assets/.+\.js)");
    auto begin = std::sregex_iterator(main_page.begin(), main_page.end(), scripts_re);
    auto end = std::sregex_iterator();
    std::vector<std::string> scripts;
    for(std::sregex_iterator i = begin; i != end; ++i) {
        std::smatch match = *i;
        scripts.push_back(match.str());
    }

    std::regex clientid_re(R"RE(\bclient_id:"(\w+)")RE");
    for(auto script = scripts.rbegin(); script != scripts.rend(); ++script) { //Seems that script with client_id is last
        std::string script_res = GetFrom(*script, main_cli);
        if (!script_res.empty()) {
            std::smatch match;
            if(std::regex_search(script_res, match, clientid_re)) {
                if(match.size() == 2) {
                    client_id = match[1].str();
                    break;
                }
            }
        }
    }

}

Track SoundCloudLoader::ParseTrack(const json& data)
{
    Track track;
    track.id = data.value("id", 0);
    track.name = data.value("title", "No name");
    track.duration = data.value("duration", 00.00) / 1000.f;
    track.track_authorization = data.value("track_authorization", "unathtorisated");
    if(data.contains("publisher_metadata") && !data["publisher_metadata"].is_null()) {
        track.artists = data["publisher_metadata"].value("artist", "Unknown");
    }
    else
        track.artists = "Unknown";

    if(data.contains("media") && !data["media"].is_null()) {
        if(data["media"].contains("transcodings") && data["media"]["transcodings"].is_array()) {
            track.besturl = data["media"]["transcodings"][0].value("url", "");
            track.bitrate = data["media"]["transcodings"][0].value("preset", "Unknown");
        }
    }
    if(track.bitrate.empty())
        track.bitrate = "Unknown";
    if(track.besturl.empty() || track.besturl.find("encrypted") != std::string::npos) {
        // std::println("ERROR! No url or encrypted steam!");
        return {};
    }
    return track;
}

Track SoundCloudLoader::GetTrack(const unsigned int id)
{
    std::shared_lock lock(client_id_mutex_);
    Track track;
    if(client_id.empty()) {
        GetClientID(client_id);
        if(client_id.empty()) {
            std::println("Critical error no client_id");
            return track;
        }
    }
    const std::string request = std::format("https://api-v2.soundcloud.com/tracks/{}?client_id={}", id, client_id);
    const std::string track_res = GetFrom(request, main_cli);
    if(track_res.empty()) {
        return track;
    }
    const json data = json::parse(track_res);
    track = ParseTrack(data);
    return track;
}

std::vector<Track> SoundCloudLoader::SearchTracks(const std::string& name, int number)
{
    std::shared_lock lock(client_id_mutex_);
    std::vector<Track> tracks;
    if(client_id.empty()) {
        GetClientID(client_id);
        if(client_id.empty()) {
            std::println("Critical error no client_id");
            return tracks;
        }
    }

    const std::string request = 
        std::format("https://api-v2.soundcloud.com/search/tracks?q={}&client_id={}&limit={}", name, client_id, number);
    const std::string track_res = GetFrom(request, main_cli);
    if(track_res.empty()) {
        return tracks;
    }
    const json data = json::parse(track_res);
    int i = 0;
    if(data.contains("collection") && data["collection"].is_array()) {
        const json collection = data["collection"];
        for(const json& track : collection) {
            if(auto t = ParseTrack(track); !t.besturl.empty())
                tracks.push_back(std::move(t));
            i++;
        }
    }
    // if(i != number) {
    //     // printf("Warining! Track count missmatch!\n"); //don't care
    // }
    return tracks;
}

std::tuple<std::string, std::string> SoundCloudLoader::DownloadTrack(const unsigned int id)
{
    std::shared_lock lock(client_id_mutex_);
    if(client_id.empty()) {
        GetClientID(client_id);
        if(client_id.empty()) {
            std::println("Critical error no client_id");
        }
        return {};
    }
    Track track = GetTrack(id);
    std::string request = std::format("{}?client_id={}+&track_authorization=", track.besturl, client_id, track.track_authorization);
    const std::string track_res = GetFrom(request, main_cli);
    const json data = json::parse(track_res);
    std::string url = data.value("url", "");
    if(url.empty()) {
        std::println("ERROR! url is empty!");
        return {};
    }
    std::vector<std::string_view> chunks(1); //Reserve first position for init.mp4
    httplib::Client playlist_cli("https://playback.media-streaming.soundcloud.cloud");
    std::string playlist = GetFrom(url, playlist_cli);
    std::string_view playlist_sv(playlist);
    if (!playlist.empty()) {
        size_t pos = 0;
        while (pos < playlist_sv.size()) {
            size_t end = playlist_sv.find('\n', pos);
            if(end == std::string::npos)
                end = playlist_sv.size();
            std::string_view line = playlist_sv.substr(pos, end - pos);
            if(!line.empty()) {
                if(line.ends_with('\r'))
                    line.remove_suffix(1);
                constexpr std::string_view kmap_prefix = "#EXT-X-MAP:URI=\"";
                if(line.starts_with(kmap_prefix)) {
                    line.remove_prefix(kmap_prefix.length());
                    size_t quote = line.find('"');
                    if(quote != std::string::npos)
                        line = line.substr(0, quote);
                    chunks[0] = line;
                    pos = end + 1;
                    continue;
                }
            }
            if(line.starts_with("https"))
                chunks.push_back(line);    
            pos = end + 1;
        }
        std::string data;
        for (const auto& chunk : chunks) {
            std::string st_chunk(chunk);
            std::string res = GetFrom(st_chunk, playlist_cli);
            if(!res.empty())
                data.append(res);
            else {
                std::println("ERROR! Can't download chunk {}", st_chunk);
                return {};
            }
        }
        if(data.size() >= 12)
            std::memcpy(data.data() + 8, "M4A ", 4);
        else {
            return {};
        }
        std::string name = std::format("{} — {}.m4a", track.name, track.artists);
        return {name, std::move(data)};
    }
    return {};
}
