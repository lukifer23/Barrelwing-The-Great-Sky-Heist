#include "save.hpp"

#include "bn_sram.h"

namespace barrelwing
{
    namespace
    {
        constexpr uint32_t save_magic = 0x42575331;
        constexpr int legacy_slot_size = 64;
        constexpr int slot_base = legacy_slot_size * 2;
        constexpr int slot_size = 128;
        constexpr int slot_count = 2;

        // Separate journal after the two legacy and two Sprint records.
        constexpr int flight_base = slot_base + slot_size * slot_count;
        constexpr int delivery_base = flight_base + 64;
        struct delivery_record
        {
            uint32_t magic = save_magic;
            uint16_t version = 4;
            uint16_t sequence = 0;
            delivery_log data;
            uint32_t checksum = 0;
        };
        static_assert(sizeof(delivery_record) == 24);

        struct legacy_record
        {
            uint32_t magic;
            uint16_t version;
            uint16_t sequence;
            uint32_t classic_best;
            uint32_t gale_best;
            uint32_t ambiguous_challenge_fields[4];
            uint32_t checksum;
        };

        struct slot_record
        {
            uint32_t magic = save_magic;
            uint16_t version = 2;
            uint16_t sequence = 0;
            uint32_t classic_best = 0;
            uint32_t gale_best = 0;
            challenge_record challenges[challenge_record_count] = {};
            uint32_t challenge_slot = 0;
            uint32_t checksum = 0;
        };

        static_assert(sizeof(slot_record) <= slot_size);
        static_assert(sizeof(legacy_record) == 36);

        uint32_t crc32(const uint8_t* data, int size)
        {
            uint32_t crc = 0xffffffff;
            for(int i = 0; i < size; ++i)
            {
                crc ^= data[i];
                for(int bit = 0; bit < 8; ++bit)
                {
                    crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
                }
            }
            return ~crc;
        }

        template<class Record>
        uint32_t checksum(const Record& record)
        {
            return crc32(reinterpret_cast<const uint8_t*>(&record), sizeof(record) - sizeof(record.checksum));
        }

        template<class Record>
        int newest_slot(Record (&records)[slot_count], int base, int stride, int version)
        {
            int selected = -1;
            for(int i = 0; i < slot_count; ++i)
            {
                Record& record = records[i];
                bn::sram::read_offset(record, base + i * stride);
                if(record.magic != save_magic || record.version != version || record.checksum != checksum(record))
                {
                    continue;
                }
                if(selected < 0 || uint16_t(record.sequence - records[selected].sequence) < 0x8000)
                {
                    selected = i;
                }
            }
            return selected;
        }
    }

    // BW1 encodes the course seed. Keep hold-to-climb records separate from
    // earlier rules without changing the SRAM layout.
    static uint32_t course_key(uint32_t seed, int sprint_class)
    {
        return 0x20000000u | (((seed << 1) | uint32_t(sprint_class)) + 1);
    }

    uint32_t save_data::challenge_best(uint32_t seed, int sprint_class) const
    {
        const uint32_t key = course_key(seed, sprint_class);
        for(const challenge_record& entry : challenges)
        {
            if(entry.key == key)
            {
                return entry.score;
            }
        }
        return 0;
    }

    void save_data::record_challenge(uint32_t seed, int sprint_class, uint32_t score)
    {
        const uint32_t key = course_key(seed, sprint_class);
        for(challenge_record& entry : challenges)
        {
            if(entry.key == key)
            {
                if(score > entry.score) entry.score = score;
                return;
            }
        }
        challenges[challenge_slot] = { key, score };
        challenge_slot = (challenge_slot + 1) % challenge_record_count;
    }

    int flight_unlock()
    {
        delivery_record records[2];
        const int active = newest_slot(records, flight_base, 32, 3);
        if(active < 0) return 0;
        const auto& log = records[active].data;
        return log.best[1] ? 2 : log.best[0] ? 1 : 0;
    }

    delivery_log load_deliveries()
    {
        delivery_record records[2];
        const int active = newest_slot(records, delivery_base, 32, 4);
        return active < 0 ? delivery_log{} : records[active].data;
    }

    save_result commit_deliveries(const delivery_log& log)
    {
        delivery_record records[2];
        const int active = newest_slot(records, delivery_base, 32, 4);
        const int target = active < 0 ? 0 : 1 - active;
        for(const auto& prior: records)
            if(prior.magic == save_magic && prior.version > 4) return save_result::newer_version;
        delivery_record record;
        record.sequence = active < 0 ? 1 : uint16_t(records[active].sequence + 1);
        record.data = log;
        record.checksum = checksum(record);
        bn::sram::write_offset(record, delivery_base + target * 32);
        return newest_slot(records, delivery_base, 32, 4) == target &&
               records[target].checksum == record.checksum ? save_result::ok : save_result::write_error;
    }

    save_data load_save()
    {
        save_data result;
        slot_record slots[slot_count];
        const int selected = newest_slot(slots, slot_base, slot_size, 2);
        if(selected >= 0)
        {
            const slot_record& record = slots[selected];
            result.classic_best = record.classic_best;
            result.gale_best = record.gale_best;
            result.sequence = record.sequence;
            result.challenge_slot = record.challenge_slot % challenge_record_count;
            for(int i = 0; i < challenge_record_count; ++i) result.challenges[i] = record.challenges[i];
            return result;
        }

        legacy_record legacy[slot_count] = {};
        const int previous = newest_slot(legacy, 0, legacy_slot_size, 1);
        if(previous >= 0)
        {
            result.classic_best = legacy[previous].classic_best;
            result.gale_best = legacy[previous].gale_best;
        }
        return result;
    }

    save_result commit_save(save_data& data)
    {
        slot_record slots[slot_count];
        const int selected = newest_slot(slots, slot_base, slot_size, 2);
        const int target = selected < 0 ? 0 : 1 - selected;
        for(const auto& prior: slots)
            if(prior.magic == save_magic && prior.version > 2) return save_result::newer_version;
        slot_record record;
        record.sequence = selected < 0 ? 1 : uint16_t(slots[selected].sequence + 1);
        record.classic_best = data.classic_best;
        record.gale_best = data.gale_best;
        record.challenge_slot = data.challenge_slot;
        for(int i = 0; i < challenge_record_count; ++i) record.challenges[i] = data.challenges[i];
        record.checksum = checksum(record);
        bn::sram::write_offset(record, slot_base + target * slot_size);
        if(newest_slot(slots, slot_base, slot_size, 2) != target ||
           slots[target].checksum != record.checksum) return save_result::write_error;
        data.sequence = record.sequence;
        return save_result::ok;
    }
}
