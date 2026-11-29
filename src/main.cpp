#include <dpp/dpp.h>
#include <cstdlib>
#include <print>
#include "soundcloudloader.h"

SoundCloudLoader skloader;

int main() {
	const char* token = std::getenv("BOT_TOKEN");
	if(!token || *token == '\0') {
		std::println(stderr, "Bot token is not set, quitting!");
		return 1;
	}
    dpp::cluster bot(token);
    
    bot.on_ready([&bot](auto event) {
        bot.global_bulk_command_create({});
        std::println("{} is ready!", bot.me.username );
        bot.global_command_create(
            dpp::slashcommand("music", "Search for a music", bot.me.id)
                .add_option(
                    dpp::command_option(dpp::co_string, "name", "Name of song", true).set_auto_complete(true)
                )
        );
    });

    bot.on_slashcommand([&bot](const dpp::slashcommand_t& event) {
        if (event.command.get_command_name() == "music") {
            std::string id = std::get<std::string>(event.get_parameter("name"));
            if(id.empty() || id == "stub" || !all_of(id.begin(), id.end(), ::isdigit)) {
                event.reply(
                    dpp::message("Type a query and pick a track from the list above.")
                );
            } else {
                event.thinking(false, [id, event](const dpp::confirmation_callback_t& callback){
                    std::thread([id, event](){
                    auto [name, data] = skloader.DownloadTrack(std::stoul(id));
                    if(name.empty() || data.empty()) {
                        event.edit_original_response(
                            dpp::message("🚫 Failed to download the track. Try again later.")
                        );
                    } else {
                        event.edit_original_response(
                            dpp::message("").add_file(name, std::move(data))
                        );
                    }
                    }).detach();
                });
            }
            
        }
    });

    bot.on_autocomplete([&bot](const dpp::autocomplete_t& event) {
        for (auto & opt : event.options) {
            if (opt.focused) {
                std::string uservalue = std::get<std::string>(opt.value);
                std::thread([&bot, uservalue, event](){
                    dpp::interaction_response response(dpp::ir_autocomplete_reply);
                    if(uservalue.empty()) {
                        response.add_autocomplete_choice(dpp::command_option_choice("🔎 Start typing a song name...", "stub"));
                    } else {
                    auto tracks = skloader.SearchTracks(uservalue, TRACKS);
                    for(auto& track : tracks) {
                        int minutes = static_cast<int>(track.duration / 60);
                        int seconds = static_cast<int>(static_cast<int>(track.duration) % 60);
                        std::string label = std::format("🎵 {:02}:{:02} {} — {}", minutes, seconds, track.name, track.artists);
                        response.add_autocomplete_choice(dpp::command_option_choice(label, std::to_string(track.id)));
                    }
                    if(tracks.empty())
                        response.add_autocomplete_choice(dpp::command_option_choice("🚫 No tracks found", "stub"));
                    }
                    bot.interaction_response_create(event.command.id, event.command.token, response);
              }).detach();
            }
            break;
        }
    });

    bot.start(dpp::st_wait);
    return 0;
}
