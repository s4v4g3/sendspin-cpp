#pragma once


#include <string>
#include <vector>
#include <map>
#include "sendspin/metadata_role.h"
#include <mutex>
#include <netinet/in.h>

namespace sendspin {

    struct Show {
        std::string track_name;
        uint32_t track_duration;
        uint32_t fps;
        std::vector<std::vector<uint8_t>> frames;
    };

    class ShowLibrary {
    public:
        ShowLibrary();
        // Add methods to manage shows here.
        const Show* get_show(std::string_view track_name, uint32_t track_duration) const;
    
    private:
        std::map<std::pair<std::string, uint32_t>, Show> shows_;
    
    };

    class ShowPlayer {
    public:
        ShowPlayer(const std::string& wled_hostname, const ShowLibrary& show_library);

        void send_frame_at_track_offset(uint32_t track_offset_ms);

        void set_is_playing(bool playing) { is_playing_ = playing; }
        bool is_playing() const { return is_playing_; }
        bool has_active_show() const { return active_show_ != nullptr; }
        const std::string& wled_hostname() const { return wled_hostname_; }
        void on_track_metadata_updated(const TrackMetadata& md);

    private:
        const std::vector<uint8_t>& get_frame_at_track_offset(uint32_t track_offset_ms);

        std::string wled_hostname_;
        bool is_playing_;
        
        const Show* active_show_;
        
        const ShowLibrary& show_library_;
        mutable std::mutex mutex_;
        int sock_fd_;
        struct sockaddr_in servaddr_{};
        int last_sent_frame_index_{-1};
    };

} // namespace sendspin