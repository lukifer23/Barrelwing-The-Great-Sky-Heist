#ifndef BARRELWING_SAVE_HPP
#define BARRELWING_SAVE_HPP

#include <cstdint>

namespace barrelwing
{
    constexpr int challenge_record_count = 12;

    struct challenge_record
    {
        uint32_t key = 0;
        uint32_t score = 0;
    };

    struct save_data
    {
        uint32_t classic_best = 0;
        uint32_t gale_best = 0;
        challenge_record challenges[challenge_record_count] = {};
        uint32_t challenge_slot = 0;
        uint16_t sequence = 0;

        [[nodiscard]] uint32_t challenge_best(uint32_t seed, int sprint_class) const;
        void record_challenge(uint32_t seed, int sprint_class, uint32_t score);
    };

    struct delivery_log
    {
        uint32_t best[3] = {};
    };
    enum class save_result { ok, newer_version, write_error };
    int flight_unlock();
    delivery_log load_deliveries();
    save_result commit_deliveries(const delivery_log& log);
    save_data load_save();
    save_result commit_save(save_data& data);
}

#endif
