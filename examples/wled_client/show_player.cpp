#include "show_player.h"
#include <fstream>
#include <nlohmann/json.hpp>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>

using nlohmann::json;

namespace sendspin {

std::vector<uint8_t> base64_decode(std::string_view input) {
    // Build a 256-entry lookup table initialized to -1
    constexpr auto build_table = []() {
        std::array<int, 256> table{};
        table.fill(-1);
        const std::string_view chars =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; ++i) {
            table[static_cast<unsigned char>(chars[i])] = i;
        }
        return table;
    };
    static constexpr auto lookup = build_table();

    std::vector<uint8_t> output;
    output.reserve((input.size() / 4) * 3);

    int val = 0;
    int valb = -8;

    for (unsigned char c : input) {
        if (c == '=') break;           // Stop at padding
        if (lookup[c] == -1) continue; // Skip whitespace or invalid chars

        val = (val << 6) + lookup[c];
        valb += 6;
        if (valb >= 0) {
            output.push_back(static_cast<uint8_t>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return output;
}

ShowLibrary::ShowLibrary() {
    const char* home_dir = getenv("HOME");
    std::ifstream f(std::string(home_dir) + "/.config/sendspin_wled_player/shows.json");
    json show_data = json::parse(f);
    for (const auto& item : show_data) {
        Show show;
        show.track_name = item["track_name"];
        show.track_duration = item["track_duration"];
        show.fps = item["fps"];
        for (const auto& frame : item["frames"]) {
            auto frame_vtr = base64_decode(frame.get<std::string>());
            frame_vtr.insert(frame_vtr.begin(), 2, 2);
            show.frames.push_back(std::move(frame_vtr));
        }
        fprintf(stderr, "Loaded show %s with %zu frames\n", show.track_name.c_str(), show.frames.size());
        shows_[{show.track_name, show.track_duration}] = std::move(show);
    }
    fprintf(stderr, "Loaded %zu shows\n", shows_.size());
}

const Show* ShowLibrary::get_show(std::string_view track_name, uint32_t track_duration) const {
    auto it = shows_.find({std::string(track_name), track_duration});
    if (it != shows_.end()) {
        return &it->second;
    }
    return nullptr;
}

void ShowPlayer::send_frame_at_track_offset(uint32_t track_offset_ms) {
    const auto& frame = get_frame_at_track_offset(track_offset_ms);
    if (!frame.empty()) {
        sendto(sock_fd_, frame.data(), frame.size(), 0, (struct sockaddr*)&servaddr_, sizeof(servaddr_));
    }

}

ShowPlayer::ShowPlayer(const std::string& wled_hostname, const ShowLibrary& library) : 
    wled_hostname_(wled_hostname), 
    show_library_(library), 
    sock_fd_(socket(AF_INET, SOCK_DGRAM, 0)), 
    is_playing_(false), active_show_(nullptr)
{
    servaddr_.sin_family = AF_INET;
    servaddr_.sin_port = htons(21324); // Example port, replace with actual WLED port
    servaddr_.sin_addr.s_addr = inet_addr(wled_hostname_.c_str());
}

const std::vector<uint8_t>& ShowPlayer::get_frame_at_track_offset(uint32_t track_offset_ms) {
    static const std::vector<uint8_t> EMPTY_FRAME;
    std::lock_guard<std::mutex> lock(mutex_);
    if (active_show_ && is_playing()) {
        uint32_t frame_index = (track_offset_ms * active_show_->fps) / 1000;
        if (frame_index < active_show_->frames.size()) {
            last_sent_frame_index_ = frame_index;
            return active_show_->frames[frame_index];
        }
    }
    last_sent_frame_index_ = -1;
    return EMPTY_FRAME;
}

void ShowPlayer::on_track_metadata_updated(const TrackMetadata& md) {
    fprintf(stderr, "track metadata updated\n");
    uint32_t duration = 0;
    if (md.progress.has_value()) {
        duration = md.progress.value().track_duration;
    }
    const Show* show = show_library_.get_show(md.title.value_or(""), duration);
    if (show) {
        { 
            std::lock_guard<std::mutex> lock(mutex_);
            active_show_ = show;
        }
        fprintf(stderr, "Show found for track: %.*s, duration: %u\n",
                static_cast<int>(md.title.value_or("").size()), md.title.value_or("").data(),
                duration);
    } else {
        fprintf(stderr, "No show found for track: %.*s, duration: %u\n",
                static_cast<int>(md.title.value_or("").size()), md.title.value_or("").data(),
                duration);
    }
}

} // namespace sendspin