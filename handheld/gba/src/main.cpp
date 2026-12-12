#include "bn_core.h"
#include "bn_array.h"
#include "bn_optional.h"
#include "bn_vector.h"
#include "bn_keypad.h"
#include "bn_math.h"
#include "bn_random.h"
#include "bn_string.h"
#include "bn_format.h"
#include "bn_sprite_ptr.h"
#include "bn_sprite_affine_mat_ptr.h"
#include "bn_sprite_text_generator.h"
#include "bn_regular_bg_ptr.h"
#include "bn_bg_palettes.h"
#include "bn_colors.h"
#include "bn_music.h"
#include "bn_music_items.h"
#include "bn_sound_items.h"

#include "bn_sprite_items_pip.h"
#include "bn_sprite_items_acorn.h"
#include "bn_sprite_items_storm_fill.h"
#include "bn_sprite_items_ui_heart.h"
#include "bn_sprite_items_spikes.h"
#include "bn_sprite_items_postbox.h"
#include "bn_regular_bg_items_bg_storm_sky.h"
#include "bn_regular_bg_items_bg_storm_mid.h"
#include "bn_regular_bg_items_bg_storm_trees.h"
#include "bn_regular_bg_items_bg_clouds.h"

#include "common_variable_8x16_sprite_font.h"

#include "challenge.hpp"
#include "course.hpp"
#include "save.hpp"
#include "trail.hpp"
#include "bn_regular_bg_items_canopy.h"
#include "bn_regular_bg_items_orchard.h"
#include "bn_regular_bg_items_foundry.h"
#include "bn_sprite_items_ledges.h"
#include "bn_sprite_items_barrel.h"
#include "bn_sprite_items_gem_blue.h"
#include "barrelwing_assets.hpp"

namespace
{
    using namespace barrelwing;

    constexpr int screen_width = 240;
    constexpr int screen_height = 160;
    constexpr int playfield_top = 25;
    constexpr int player_x = 112;
    constexpr int player_min_y = 80;
    constexpr int player_max_y = 236;
    constexpr int gate_pool = 8;
    constexpr int acorn_pool = gate_pool * 3;

    constexpr int physics_gravity = 620;
    constexpr int flap_velocity = -250;
    constexpr int repeat_ms = 250;
    constexpr int flap_cooldown_ms = 150;
    constexpr int max_fall = 280;

    struct sprint_class
    {
        const char* label;
        int hearts;
        int speed;
        int top_speed;
        int gap_min;
        int gap_max;
    };

    constexpr sprint_class classes[2] = {
        { "CLASSIC", 3, 110, 195, 96, 112 },
        { "GALE", 1, 145, 215, 72, 86 },
    };

    enum class state
    {
        title,
        code_entry,
        ready,
        playing,
        paused,
        over,
    };

    struct gate_runtime
    {
        bn::fixed x;
        int gap_y = 0;
        int gap_h = 0;
        bool has_acorns = false;
        bool taken[3] = { false, false, false };
        bool passed = false;
        bool spike_hit = false;
        bool spikes = false;
        int acorn_y[3] = { 0, 0, 0 };
    };

    state current_state = state::title;
    int result_delay = 0;
    bn::random system_random;
    save_data saved;
    course sprint_course;

    sprint_class current_class = classes[0];
    int class_index = 0;
    enum mode { delivery, classic, gale, practice, family };
    int selection = delivery;
    using mail::routes;
    mail::trail runner;
    bool route_scenery = false;
    int surface_frames[24] = {};
    bn::vector<bn::sprite_ptr,24> surfaces;
    bn::vector<bn::sprite_ptr,3> jewels, drums;
    delivery_log deliveries;
    int route_index = 0;
    bool on_route = false;
    bool delivered = false;
    save_result last_save = save_result::ok;
    const char* save_message()
    {
        return last_save==save_result::newer_version ? "NEWER SAVE / NOT WRITTEN" : "SAVE FAILED / RETRY RUN";
    }
    bool pending_route_save = false;
    bool pending_sprint_save = false;

    int previous_unlock = 0;
    int next_route()
    {
        return !deliveries.best[0] ? 0 : !deliveries.best[1] ? 1 : 2;
    }

    int unlocked_route()
    {
        return previous_unlock > next_route() ? previous_unlock : next_route();
    }
    bool training = false;
    bool repeat_armed = false;
    int buffered_flap = 0;
    int blocked = 0;
    volatile int missed_frames = 0;
    volatile int peak_play_ticks = 0;
    int cached_top[gate_pool] = {};
    int cached_bottom[gate_pool] = {};
    bool challenge_mode = false;
    uint32_t run_seed = 0;

    bn::fixed player_y = 132;
    bn::fixed player_velocity = 0;
    int hearts = 3;
    int invulnerable_ms = 0;
    int last_flap_ms = -1000;
    int elapsed_ms = 0;
    int score = 0;
    int acorn_score = 0;
    int passed_count = 0;
    // Each layer scrolls an integral number of 256px repeats per window.
    // Keep gate coordinates relative before converting to 20.12 fixed point.
    constexpr int scroll_window = 256 * 64;
    int distance_base = 0;
    bn::fixed distance = 0;
    int metres() { return distance_base + distance.round_integer(); }
    int frame_counter = 0;
    int last_hud_score = -1;
    int last_hud_distance = -1;
    int last_hud_hearts = -1;
    int last_blocked = 0;

    gate_runtime gates[gate_pool];
    constexpr int spike_offset = 96;
    int spawned_count = 0;
    int gate_count = 0;

    char code_chars[6] = { '0', '0', '0', '0', '0', '0' };
    int code_cursor = 0;
    bool code_error = false;
    int code_repeat = 0;

    bn::optional<bn::sprite_ptr> postbox;
    bn::optional<bn::sprite_ptr> pip;
    bn::vector<bn::sprite_ptr, acorn_pool> acorn_sprites;
    bn::vector<bn::sprite_ptr, gate_pool> spike_sprites;
    bn::vector<bn::sprite_ptr, gate_pool> gate_tops;
    bn::vector<bn::sprite_ptr, gate_pool> gate_bottoms;
    bn::vector<bn::sprite_ptr, 3> heart_sprites;

    bn::optional<bn::regular_bg_ptr> sky_bg;
    bn::optional<bn::regular_bg_ptr> mid_bg;
    bn::optional<bn::regular_bg_ptr> tree_bg;
    bn::optional<bn::regular_bg_ptr> cloud_bg;

    bn::sprite_text_generator text_generator(common::variable_8x16_sprite_font);
    bn::vector<bn::sprite_ptr, 128> text_sprites;

    int screen_x(bn::fixed world_x)
    {
        return (world_x / 2).round_integer() - screen_width / 2;
    }

    int screen_y(int world_y)
    {
        return playfield_top + world_y / 2 - screen_height / 2;
    }

    int speed_for_elapsed()
    {
        const int value = current_class.speed + elapsed_ms / 900;
        return value < current_class.top_speed ? value : current_class.top_speed;
    }

    int scroll_speed()
    {
        if(training) return 55;
        // Keep authored gate spacing while giving Classic a longer runway.
        const int ramp = 62 + elapsed_ms / 150;
        const int normal = speed_for_elapsed();
        return class_index == 0 && ramp < normal ? ramp : normal;
    }

    void refresh_heart_visibility()
    {
        for(int i = 0; i < 3; ++i)
        {
            heart_sprites[i].set_visible(!training && i < hearts && (current_state == state::playing || current_state == state::paused || current_state == state::ready));
        }
    }

    void hide_all_game_sprites()
    {
        if(route_scenery)
        {
            route_scenery=false;
            surfaces.clear();
            jewels.clear();
            drums.clear();
            pip->set_horizontal_flip(false);
            sky_bg->set_item(bn::regular_bg_items::bg_storm_sky);
            for(auto* layer:{&tree_bg,&mid_bg,&cloud_bg}) (*layer)->set_visible(true);
            for(int i=0;i<3;++i) heart_sprites[i].set_position(-14+i*14,-61);
        }
        postbox->set_visible(false);
        pip->set_visible(false);
        for(int i = 0; i < gate_pool; ++i)
        {
            spike_sprites[i].set_visible(false);
            gate_tops[i].set_visible(false);
            gate_bottoms[i].set_visible(false);
        }
        for(int i = 0; i < acorn_pool; ++i)
        {
            acorn_sprites[i].set_visible(false);
        }
        for(int i = 0; i < 3; ++i)
        {
            heart_sprites[i].set_visible(false);
        }
    }

    void write_text(const bn::string_view& line, int y)
    {
        text_generator.generate(0, y, line, text_sprites);
    }

    bn::string<16> run_code()
    {
        char encoded[7] = {};
        encode_challenge(run_seed, class_index, encoded);
        bn::string<16> code("BW1-");
        code.append(encoded);
        return code;
    }

    uint32_t current_best()
    {
        if(on_route) return deliveries.best[route_index];
        return challenge_mode ? saved.challenge_best(run_seed, class_index)
            : class_index == 0 ? saved.classic_best : saved.gale_best;
    }

    // The shared 8x16 font uses palette indices 12 and 14 for outline and ink.
    alignas(4) constexpr bn::color accent_colors[16] = {
        {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, {}, bn::color(6, 3, 1), {}, bn::color(31, 26, 5), {}
    };
    constexpr bn::sprite_palette_item accent(accent_colors, bn::bpp_mode::BPP_4);

    void highlight(const bn::string_view& line, int y)
    {
        auto normal = text_generator.palette_item();
        text_generator.set_palette_item(accent);
        write_text(line, y);
        text_generator.set_palette_item(normal);
    }

    void render_title()
    {
        pip->set_visible(true);
        pip->set_scale(1);
        pip->set_position(-92, -34 + selection * 15);
        text_sprites.clear();
        text_generator.set_center_alignment();
        write_text("BARRELWING", -67);
        write_text("SKY SPRINT", -52);
        constexpr const char* names[] = { "DELIVERIES", "CLASSIC ENDLESS", "GALE ENDLESS", "PRACTICE", "FAMILY CHALLENGE" };
        for(int i = 0; i < 5; ++i)
        {
            const int y = -34 + i * 15;
            if(i == selection)
            {
                bn::string<32> line(">  ");
                line.append(names[i]);
                line.append("  <");
                highlight(line, y);
            }
            else write_text(names[i], y);
        }
        if(selection == delivery)
        {
            if(next_route() == 2 && deliveries.best[2]) write_text("3 / 3 COMPLETE   CHOOSE ROUTE", 44);
            else if(!next_route()) write_text("START HERE   /   3 SHORT ROUTES", 44);
            else write_text("CONTINUE ROUTE " + bn::to_string<48>(next_route() + 1) + " / 3", 44);
        }
        else if(selection == classic) write_text("3 HEARTS   BEST " + bn::to_string<48>(saved.classic_best), 44);
        else if(selection == gale) write_text("FAST / 1 HEART   BEST " + bn::to_string<48>(saved.gale_best), 44);
        else if(selection == practice) write_text("SLOW / WIDE GAPS / NO SCORE", 44);
        else write_text("RACE A FRIEND'S CODE", 44);
        highlight("DPAD  CHOOSE     A  SELECT", 60);
        write_text("TEKKO EXIT  SELECT + START", 72);
    }

    void render_code_entry()
    {
        text_sprites.clear();
        text_generator.set_center_alignment();
        write_text("FAMILY CHALLENGE", -66);
        write_text("ENTER SHORT CODE", -50);
        bn::string<16> code;
        code.append("BW1-");
        for(int i = 0; i < 6; ++i)
        {
            if(i == code_cursor) code.append("[");
            code.append(code_chars[i]);
            if(i == code_cursor) code.append("]");
        }
        highlight(code, -22);
        write_text("CHAR " + bn::to_string<48>(code_cursor + 1) + " / 6", 0);
        write_text("UP/DOWN LETTER", 20);
        write_text("LEFT/RIGHT MOVE", 36);
        write_text(code_cursor==5?"A CONFIRM   B BACK":"A NEXT   B BACK", 52);
        if(code_error)
        {
            write_text("INVALID CODE", 70);
        }
    }

    void prepare_scenery()
    {
        route_scenery=true;
        for(auto* layer:{&tree_bg,&mid_bg,&cloud_bg}) (*layer)->set_visible(false);
        if(route_index==0) sky_bg->set_item(bn::regular_bg_items::canopy);
        else if(route_index==1) sky_bg->set_item(bn::regular_bg_items::orchard);
        else sky_bg->set_item(bn::regular_bg_items::foundry);
        if(!surfaces.empty()) return;
        for(int i=0;i<24;++i)
        {
            surface_frames[i]=route_index;
            surfaces.push_back(bn::sprite_items::ledges.create_sprite(0,0,route_index));
            surfaces.back().set_bg_priority(1);
            surfaces.back().set_visible(false);
        }
        for(int i=0;i<3;++i)
        {
            jewels.push_back(bn::sprite_items::gem_blue.create_sprite(0,0));
            drums.push_back(bn::sprite_items::barrel.create_sprite(0,0));
            jewels.back().set_bg_priority(0);
            jewels.back().set_visible(false);
            drums.back().set_bg_priority(0);
            drums.back().set_visible(false);
        }
    }

    void render_ready()
    {
        text_sprites.clear();
        text_generator.set_center_alignment();
        if(on_route)
        {
            prepare_scenery();
            highlight(routes[route_index].name, -43);
            write_text(routes[route_index].mission, -26);
            write_text(route_index==0 ? "A JUMP / FLAP   DOWN+A DROP" :
                       route_index==1 ? "UP TO CLIMB   A TO JUMP OFF" : "JUMP SPIKES   DASH BARRELS", -8);
            if(unlocked_route()) write_text("LEFT / RIGHT  CHANGE ROUTE", 10);
            else write_text("TAP A AGAIN IN THE AIR", 10);
            highlight("A  START   B  BACK", 28);
            return;
        }
        highlight(training ? "PRACTICE" : current_class.label, -42);
        if(training) write_text("NO SCORE / ENDLESS TRIES", -25);
        else write_text(run_code(), -25);
        write_text(training ? "FLY THROUGH THE GAPS" : "PILLARS SAFE / AVOID SPIKES", -8);
        write_text("HOLD A TO CLIMB / RELEASE TO DROP", 12);
        highlight("A  FLY   B  BACK", 30);
    }

    void render_pause()
    {
        text_sprites.clear();
        text_generator.set_center_alignment();
        highlight("PAUSED", -40);
        if(on_route)
        {
            write_text(routes[route_index].mission, -20);
            write_text("A JUMP / FLAP   B DASH", 32);
        }
        write_text("A / START  RESUME", 0);
        write_text("B  QUIT TO TITLE", 18);
        highlight("TEKKO EXIT  SELECT + START", 48);
    }

    void render_over()
    {
        text_sprites.clear();
        text_generator.set_center_alignment();
        if(on_route)
        {
            write_text(routes[route_index].name, -66);
            highlight(delivered ? (route_index == 2 ? "ALL MAIL DELIVERED!" : "DELIVERY COMPLETE!") :
                      "OUT OF HEARTS", -46);
            write_text("ACORNS " + bn::to_string<48>(runner.nuts) + "   FALLS " + bn::to_string<48>(runner.falls), -25);
            write_text("SCORE " + bn::to_string<48>(score), -8);
            if(last_save!=save_result::ok) highlight(save_message(), 10);
            else write_text("ROUTE BEST " + bn::to_string<48>(current_best()), 10);
            if(delivered && route_index == 2) write_text("PIP BEAT THE STORM!", 27);
            else if(delivered) write_text(route_index == 0 ? "NEXT  ORCHARD RUN" : "NEXT  STORM EXPRESS", 27);
            highlight(delivered && route_index < 2 ? "A  NEXT DELIVERY" : "A  TRY AGAIN", 45);
            write_text("B  TITLE", 62);
            return;
        }
        write_text(challenge_mode ? "CHALLENGE OVER" : "SPRINT OVER", -66);
        highlight("SPIKE HIT / NO HEARTS", -48);
        write_text("SCORE " + bn::to_string<48>(score), -26);
        write_text("DISTANCE " + bn::to_string<48>(metres()) + "m", -10);
        if(last_save!=save_result::ok) highlight(save_message(), 8);
        else write_text(bn::string<48>(challenge_mode?"COURSE BEST ":"CLASS BEST ") + bn::to_string<48>(current_best()), 8);
        write_text(run_code(), 25);
        write_text("A  PLAY AGAIN", 45);
        write_text("B  TITLE", 62);
    }

    void render_hud()
    {
        text_sprites.clear();
        text_generator.set_left_alignment();
        if(training || blocked)
        {
            text_generator.set_center_alignment();
            if(training) highlight("PRACTICE   START  PAUSE", -70);
            else highlight("BLOCKED", -72);
            if(blocked) highlight(blocked > 0 ? "HOLD A TO CLIMB" : "LET GO TO DROP", 70);
            else write_text("HOLD A TO FLY THROUGH GAPS", 70);
            return;
        }
        if(on_route)
        {
            const auto& level=routes[route_index];
            const int amount=runner.cargo(level);
            const auto target=runner.next(level);
            const int dx=target.x-runner.px();
            const bool climb=runner.needs_climb(level);
            const bool ready=!climb && amount>=level.quota;
            const bool charge=level.type==mail::job_type::charge && !ready;
            const bool drop=target.y>runner.py() && runner.can_drop(level);
            const char* direction=dx<-9?"<":dx>9?">":climb?"UP":drop?"DROP":
                                  target.y<runner.py()-12?"JUMP":charge?"B":"DOWN";
            text_generator.generate(-74,-71,bn::string<48>(level.job)+" "+bn::to_string<48>(amount)+"/"+
                                    bn::to_string<48>(level.quota),text_sprites);
            text_generator.set_right_alignment();
            if(climb)
                text_generator.generate(112,-71,bn::string<48>("CLIMB ")+bn::to_string<48>(runner.climbs())+"/2 "+direction,text_sprites);
            else text_generator.generate(112,-71,bn::string<48>(ready?"POSTBOX ":charge?"DASH ":"NEXT ")+direction,text_sprites);
            text_generator.set_center_alignment();
            if(runner.recovery) highlight("SAFE LANDING   NO HARM",70);
            else if(runner.shield>55) highlight("-1 HEART",70);
            else if(climb && mail::abs_i(dx)<=10)
                highlight(runner.py()<=target.y?"DOWN THEN CLIMB UP":"HOLD UP TO THE TOP",70);
            else if(!ready && drop && mail::abs_i(dx)<40) highlight("DOWN + A   DROP THROUGH",70);
            else if(charge && mail::abs_i(dx)<56)
                highlight(runner.cooldown?"DASH CHARGING":"B  DASH THROUGH GEM",70);
            else if(runner.px()<140 && runner.tick<230)
            {
                if(route_index==0) highlight("DPAD RUN   A JUMP   B DASH",70);
                if(route_index==1) highlight("UP / DOWN  CLIMB LADDERS",70);
                if(route_index==2) highlight("JUMP SPIKES   B DASH BARRELS",70);
            }
            else if(runner.px()>level.width-100 && !ready) highlight("GO BACK FOR MISSING CARGO",70);
            else if(runner.grip>=0) highlight("A  JUMP OFF",70);
            else if(runner.floor<0 && runner.flap && runner.py()>137) highlight("A  FLAP",62);
            else if(runner.cooldown>0) write_text("DASH CHARGING",70);
            return;
        }
        text_generator.generate(-112, -72, "SCORE " + bn::to_string<48>(score), text_sprites);
        text_generator.set_right_alignment();
        text_generator.generate(112, -72, "BEST " + bn::to_string<48>(current_best()), text_sprites);
        text_generator.set_center_alignment();
        if(invulnerable_ms > 0) highlight("-1 HEART", -72);
        else write_text(current_class.label, -72);
        text_generator.set_left_alignment();
        text_generator.generate(-112, 72, bn::to_string<48>(metres()) + "m", text_sprites);
        text_generator.set_right_alignment();
        text_generator.generate(112, 72, "GATES " + bn::to_string<48>(passed_count), text_sprites);
    }

    void reset_run(bool challenge, uint32_t seed, int selected_class)
    {
        challenge_mode = challenge;
        on_route = !challenge && selection == delivery;
        delivered = false;
        last_save = save_result::ok;
        training = !challenge && selection == practice;
        repeat_armed = false;
        buffered_flap = blocked = 0;
        run_seed = seed;
        class_index = selected_class;
        current_class = classes[class_index];
        if(training) current_class.gap_min = current_class.gap_max = 124;
        sprint_course.reset(seed);
        player_y = 132;
        player_velocity = 0;
        hearts = current_class.hearts;
        invulnerable_ms = 0;
        last_flap_ms = -1000;
        elapsed_ms = 0;
        score = 0;
        acorn_score = 0;
        passed_count = 0;
        distance_base = 0;
        distance = 0;
        frame_counter = 0;
        spawned_count = 0;
        gate_count = 0;
        last_hud_score = -1;
        last_hud_distance = -1;
        last_hud_hearts = -1;
        for(int i = 0; i < gate_pool; ++i)
        {
            gates[i] = gate_runtime();
        }
        current_state = state::ready;
        hide_all_game_sprites();
        for(auto* bg : {&sky_bg, &mid_bg, &tree_bg, &cloud_bg}) (*bg)->set_x(0);
        pip->set_visible(true);
        pip->set_scale(1);
        pip->set_position(0, 55);
        pip->set_tiles(bn::sprite_items::pip.tiles_item(), 0);
        refresh_heart_visibility();
        render_ready();
    }

    void spawn_gate()
    {
        if(gate_count >= gate_pool)
        {
            return;
        }
        const course_gate next = sprint_course.next(speed_for_elapsed(), elapsed_ms, current_class.gap_min, current_class.gap_max);
        gate_runtime& gate = gates[gate_count++];
        gate.x = bn::fixed(next.x - distance_base) - distance;
        gate.gap_y = next.gap_y;
        gate.gap_h = next.gap_h;
        gate.has_acorns = next.has_acorns;
        gate.passed = false;
        gate.spike_hit = false;
        gate.spikes = !training && spawned_count % 3 == 1;
        ++spawned_count;
        for(int i = 0; i < 3; ++i)
        {
            gate.acorn_y[i] = next.acorn_y[i];
            gate.taken[i] = false;
        }
    }

    void ensure_gates()
    {
        while(gate_count < gate_pool)
        {
            if(bn::fixed(sprint_course.next_x() - distance_base) - distance > 580) break;
            spawn_gate();
        }
    }

    void remove_offscreen_gates()
    {
        int write = 0;
        for(int read = 0; read < gate_count; ++read)
        {
            if(gates[read].x > bn::fixed(-120))
            {
                if(write != read)
                {
                    gates[write] = gates[read];
                }
                ++write;
            }
        }
        gate_count = write;
    }

    void update_gate_visuals()
    {
        for(int i = 0; i < gate_pool; ++i)
        {
            if(i >= gate_count)
            {
                spike_sprites[i].set_visible(false);
                gate_tops[i].set_visible(false);
                gate_bottoms[i].set_visible(false);
                for(int j = 0; j < 3; ++j)
                {
                    acorn_sprites[i * 3 + j].set_visible(false);
                }
                continue;
            }
            const gate_runtime& gate = gates[i];
            const int spike_x = screen_x(gate.x + spike_offset);
            spike_sprites[i].set_visible(gate.spikes && spike_x > -128 && spike_x < 128);
            if(gate.spikes) spike_sprites[i].set_position(spike_x, screen_y(226));
            const int x = screen_x(gate.x);
            const int top_height = gate.gap_y - gate.gap_h / 2;
            const int gap_bottom = gate.gap_y + gate.gap_h / 2;
            const int bottom_height = course_height - gap_bottom;
            const bool visible = x > -screen_width / 2 - 17 && x < screen_width / 2 + 17;
            gate_tops[i].set_visible(visible && top_height > 0);
            gate_bottoms[i].set_visible(visible && bottom_height > 0);
            if(!visible)
            {
                for(int j = 0; j < 3; ++j) acorn_sprites[i * 3 + j].set_visible(false);
                continue;
            }
            if(top_height > 0)
            {
                gate_tops[i].set_position(x, screen_y(top_height / 2));
                if(cached_top[i] != top_height)
                {
                    cached_top[i] = top_height;
                    gate_tops[i].set_scale(bn::fixed(17) / 32, bn::fixed(top_height) / 128);
                }
            }
            if(bottom_height > 0)
            {
                gate_bottoms[i].set_position(x, screen_y(gap_bottom + bottom_height / 2));
                if(cached_bottom[i] != bottom_height)
                {
                    cached_bottom[i] = bottom_height;
                    gate_bottoms[i].set_scale(bn::fixed(17) / 32, bn::fixed(bottom_height) / 128);
                }
            }
            for(int j = 0; j < 3; ++j)
            {
                const int acorn_x = (gate.x - 30 - j * 22).round_integer();
                const int acorn_screen_x = screen_x(bn::fixed(acorn_x));
                const bool show = gate.has_acorns && !gate.taken[j] && acorn_screen_x > -screen_width / 2 - 8 && acorn_screen_x < screen_width / 2 + 8;
                acorn_sprites[i * 3 + j].set_visible(show);
                if(show)
                {
                    acorn_sprites[i * 3 + j].set_position(acorn_screen_x, screen_y(gate.acorn_y[j]));
                }
            }
        }
    }

    void update_hud()
    {
        if(last_hud_hearts != hearts || last_blocked != blocked ||
           (!training && !blocked && frame_counter % 6 == 0 &&
            (last_hud_score != score || last_hud_distance != metres())))
        {
            last_hud_score = score;
            last_hud_distance = metres();
            last_blocked = blocked;
            last_hud_hearts = hearts;
            render_hud();
            refresh_heart_visibility();
        }
    }

    void update_backgrounds()
    {
        sky_bg->set_x(-distance * (bn::fixed(1) / 64));
        cloud_bg->set_x(-distance * (bn::fixed(3) / 64));
        mid_bg->set_x(-distance * (bn::fixed(6) / 64));
        tree_bg->set_x(-distance * (bn::fixed(10) / 64));
    }

    void finish_run()
    {
        current_state = state::over;
        result_delay = 30;
        bn::music::stop();
        if(on_route)
        {
            delivered = runner.arrived;
            if(delivered)
            {
                score += hearts * 100;
                if(uint32_t(score) > deliveries.best[route_index])
                {
                    deliveries.best[route_index] = uint32_t(score);
                    pending_route_save = true;
                }
                if(pending_route_save)
                {
                    last_save = commit_deliveries(deliveries);
                    pending_route_save = last_save != save_result::ok;
                }
            }
            hide_all_game_sprites();
            if(delivered) bn::sound_items::ui_confirm.play(0.6);
            else bn::sound_items::defeat.play(0.5);
            render_over();
            return;
        }
        if(uint32_t(score) > current_best())
        {
            pending_sprint_save = true;
            if(challenge_mode) saved.record_challenge(run_seed, class_index, uint32_t(score));
            else if(class_index == 0) saved.classic_best = uint32_t(score);
            else saved.gale_best = uint32_t(score);
        }
        if(pending_sprint_save)
        {
            last_save = commit_save(saved);
            pending_sprint_save = last_save != save_result::ok;
        }
        hide_all_game_sprites();
        bn::sound_items::defeat.play(0.5);
        render_over();
    }

    void hit_player()
    {
        if(invulnerable_ms > 0)
        {
            return;
        }
        if(!training) --hearts;
        invulnerable_ms = 1200;
        bn::sound_items::hurt.play(0.6);
        refresh_heart_visibility();
    }

    void update_playing(bool flap_pressed)
    {
        const int speed = scroll_speed();
        const bn::fixed frame = bn::fixed(1) / 60;
        const int previous_elapsed_ms = elapsed_ms;
        ++frame_counter;
        elapsed_ms = int(int64_t(frame_counter) * 1000 / 60);
        bn::fixed travelled = bn::fixed(speed) / 60;
        player_velocity += bn::fixed(physics_gravity).safe_multiplication(frame);
        if(player_velocity > bn::fixed(max_fall))
        {
            player_velocity = bn::fixed(max_fall);
        }
        if(!bn::keypad::a_held()) repeat_armed = false;
        if(flap_pressed)
        {
            repeat_armed = true;
            buffered_flap = 5;
        }
        const int since_flap = elapsed_ms - last_flap_ms;
        if((buffered_flap && since_flap >= flap_cooldown_ms) || (repeat_armed && since_flap >= repeat_ms))
        {
            buffered_flap = 0;
            // A late tap must reverse even a terminal-speed fall.
            player_velocity = flap_velocity;
            last_flap_ms = elapsed_ms;
            bn::sound_items::flap.play(0.45);
        }
        if(buffered_flap) --buffered_flap;
        player_y += player_velocity.safe_multiplication(frame);
        if(player_y < bn::fixed(player_min_y))
        {
            player_y = bn::fixed(player_min_y);
            player_velocity = 0;
        }
        else if(player_y > bn::fixed(player_max_y))
        {
            player_y = bn::fixed(player_max_y);
            player_velocity = 0;
        }
        if(invulnerable_ms > 0)
        {
            invulnerable_ms -= elapsed_ms - previous_elapsed_ms;
            if(invulnerable_ms <= 0)
            {
                invulnerable_ms = 0;
                last_hud_hearts = -1;
            }
        }

        // Solid terrain stops travel but never deals damage.
        blocked = 0;
        for(int i = 0; i < gate_count; ++i)
        {
            gate_runtime& gate = gates[i];
            if(gate.x <= 88 || gate.x - travelled >= 136) continue;
            const int top = gate.gap_y - gate.gap_h / 2 + 21;
            const int bottom = gate.gap_y + gate.gap_h / 2 + 3;
            if(player_y < top || player_y > bottom)
            {
                if(gate.x >= 136)
                {
                    travelled = gate.x - 136;
                    blocked = player_y > bottom ? 1 : -1;
                }
                else
                {
                    player_y = player_y < top ? top : bottom;
                    player_velocity = 0;
                }
            }
            break;
        }
        // Separate 32 x 20 floor hazards. Pip spans x=105..119, feet at y-3.
        if(player_y > 219)
        {
            for(int i = 0; i < gate_count; ++i)
            {
                gate_runtime& gate = gates[i];
                if(!gate.spikes || gate.spike_hit) continue;
                const bn::fixed x = gate.x - travelled + spike_offset;
                if(x > 89 && x < 135)
                {
                    gate.spike_hit = true;
                    hit_player();
                }
            }
        }
        distance += travelled;
        if(distance >= scroll_window)
        {
            distance -= scroll_window;
            distance_base += scroll_window;
        }
        if(!hearts)
        {
            score = metres() / 6 + acorn_score;
            finish_run();
            return;
        }
        const int player_int_y = player_y.round_integer();
        for(int i = 0; i < gate_count; ++i)
        {
            gate_runtime& gate = gates[i];
            gate.x -= travelled;
            if(!gate.passed && gate.x <= 88)
            {
                gate.passed = true;
                ++passed_count;
            }
            if(gate.has_acorns)
            {
                for(int j = 0; j < 3; ++j)
                {
                    if(gate.taken[j])
                    {
                        continue;
                    }
                    const int acorn_x = (gate.x - 30 - j * 22).round_integer();
                    if(acorn_x > 100 && acorn_x < 124 && gate.acorn_y[j] > player_int_y - 26 &&
                       gate.acorn_y[j] < player_int_y + 2)
                    {
                        gate.taken[j] = true;
                        acorn_score += 25;
                        bn::sound_items::coin.play(0.35);
                    }
                }
            }
        }
        remove_offscreen_gates();
        ensure_gates();
        score = metres() / 6 + acorn_score;
        pip->set_position(screen_x(bn::fixed(player_x)), screen_y(player_int_y) - assets::pip_feet_from_center * 3 / 4);
        pip->set_visible(true);
        if(elapsed_ms - last_flap_ms < 140)
        {
            pip->set_tiles(bn::sprite_items::pip.tiles_item(), 14);
        }
        else if(invulnerable_ms > 0)
        {
            pip->set_tiles(bn::sprite_items::pip.tiles_item(), 18 + (frame_counter / 8) % 2);
        }
        else
        {
            pip->set_tiles(bn::sprite_items::pip.tiles_item(), 8 + (frame_counter / 5) % 6);
        }
        update_gate_visuals();
        update_backgrounds();
        update_hud();
    }

    void start_challenge(const challenge& code)
    {
        challenge_mode = true;
        reset_run(true, code.seed, code.sprint_class);
        bn::music_items::sprint_loop.play(0.4);
    }

    void update_code_entry()
    {
        int step = 0;
        if(bn::keypad::up_pressed())
        {
            step = 1; code_repeat = 0;
        }
        else if(bn::keypad::down_pressed())
        {
            step = -1; code_repeat = 0;
        }
        else if(bn::keypad::up_held() || bn::keypad::down_held())
        {
            ++code_repeat;
            if(code_repeat > 12 && code_repeat % 4 == 0)
            {
                step = bn::keypad::up_held() ? 1 : -1;
            }
        }
        else
        {
            code_repeat = 0;
        }
        if(step != 0)
        {
            const char* alphabet = challenge_alphabet();
            int index = 0;
            while(alphabet[index] && alphabet[index] != code_chars[code_cursor])
            {
                ++index;
            }
            index = (index + step + 32) % 32;
            code_chars[code_cursor] = alphabet[index];
            code_error = false;
            render_code_entry();
        }
        if(bn::keypad::left_pressed())
        {
            code_cursor = code_cursor > 0 ? code_cursor - 1 : 5;
            render_code_entry();
        }
        else if(bn::keypad::right_pressed())
        {
            code_cursor = (code_cursor + 1) % 6;
            render_code_entry();
        }
        if(bn::keypad::a_pressed())
        {
            if(code_cursor < 5)
            {
                code_cursor++;
                code_error = false;
                render_code_entry();
            }
            else
            {
                challenge code;
                if(decode_challenge(code_chars, code))
                {
                    start_challenge(code);
                }
                else
                {
                    code_error = true;
                    bn::sound_items::defeat.play(0.5);
                    render_code_entry();
                }
            }
        }
        else if(bn::keypad::b_pressed() || bn::keypad::start_pressed())
        {
            current_state = state::title;
            render_title();
        }
    }

    void begin_normal()
    {
        uint32_t seed = system_random.get() & ((1u << challenge_seed_bits) - 1);
        if(seed == 0)
        {
            seed = 1;
        }
        reset_run(false, seed, class_index);
        bn::music_items::sprint_loop.play(0.4);
    }

    void handle_title()
    {
        const bool next = bn::keypad::right_pressed() || bn::keypad::down_pressed();
        const bool prev = bn::keypad::left_pressed() || bn::keypad::up_pressed();
        if(next != prev)
        {
            selection = (selection + (next ? 1 : 4)) % 5;
            bn::sound_items::ui_confirm.play(0.3);
            render_title();
            return;
        }
        const bool confirm = bn::keypad::a_pressed() || bn::keypad::start_pressed();
        if(confirm && selection != family)
        {
            if(selection == delivery) route_index = next_route();
            class_index = selection == gale ? 1 : 0;
            begin_normal();
        }
        else if(bn::keypad::b_pressed() || (confirm && selection == family))
        {
            hide_all_game_sprites();
            current_state = state::code_entry;
            code_cursor = 0;
            code_error = false;
            render_code_entry();
        }
    }

    void return_to_title()
    {
        bn::music::stop();
        hide_all_game_sprites();
        current_state = state::title;
        render_title();
    }

    void show_trail()
    {
        const mail::plan& level=routes[route_index];
        const int cam=runner.camera;
        sky_bg->set_x(-cam/6);
        int used=0;
        auto tile=[&](int left,int top,int frame)
        {
            if(left+32<=cam || left>=cam+240) return;
            auto& sprite=surfaces[used];
            if(surface_frames[used]!=frame)
            {
                sprite.set_tiles(bn::sprite_items::ledges.tiles_item(),frame);
                surface_frames[used]=frame;
            }
            ++used;
            sprite.set_position(left+16-cam-120,top+8-80);
            sprite.set_visible(true);
        };
        for(int i=0;i<level.count;++i)
        {
            auto g=level.ground[i];
            for(int j=0;j<g.tiles;++j)
                tile(g.x+j*32,runner.surface(g),g.lift?3:route_index);
        }
        for(auto l:level.ladders)
            if(l.x) for(int j=0;j<4;++j) tile(l.x-16,l.y+16*j,4);
        while(used<surfaces.size()) surfaces[used++].set_visible(false);

        auto place=[&](bn::sprite_ptr& sprite, mail::point p,int dy,bool show)
        {
            bool visible=p.x && show && p.x>cam-10 && p.x<cam+250;
            sprite.set_visible(visible);
            if(visible) sprite.set_position(p.x-cam-120,p.y-80+dy);
        };
        for(int i=0;i<24;++i)
            place(acorn_sprites[i],level.nuts[i],0,!(runner.taken&(1u<<i)));
        for(int i=0;i<3;++i)
        {
            place(jewels[i],level.gems[i],mail::trail::wave(runner.tick/6,4)-2,!(runner.gems&(1<<i)));
            auto b=level.barrels[i];
            if(b.left) place(drums[i],{runner.barrel_x(b),b.y},0,!(runner.crushed&(1<<i)));
        }
        for(int i=0;i<5;++i) place(spike_sprites[i],level.spikes[i],-5,true);
        place(*postbox,level.box,-9,true);
        pip->set_position(runner.px()-cam-120,runner.py()-90);
        pip->set_horizontal_flip(runner.facing<0);
        pip->set_visible(runner.recovery || !runner.shield || runner.shield%10>=2);
        const int anim=runner.hit?18:runner.dash?15:runner.grip>=0?(runner.tick/6)%8:
            runner.floor<0?(runner.vy<0?14:16):runner.vx?8+(runner.tick/4)%6:(runner.tick/9)%8;
        pip->set_tiles(bn::sprite_items::pip.tiles_item(),anim);
    }

    void start_trail()
    {
        const mail::plan& plan=routes[route_index];
        runner.start(plan);
        pip->set_scale(1);
        for(int i=0;i<3;++i) heart_sprites[i].set_position(-111+i*12,-71);
        show_trail();
        render_hud();
    }

    void advance_trail()
    {
        const auto& level=routes[route_index];
        int dx=int(bn::keypad::right_held())-int(bn::keypad::left_held());
        int dy=int(bn::keypad::down_held())-int(bn::keypad::up_held());
        const int prior_floor=runner.floor;
        runner.step(level,{dx,dy,bn::keypad::a_pressed(),bn::keypad::a_held(),bn::keypad::b_pressed()});
        frame_counter=runner.tick;
        hearts=runner.lives;
        acorn_score=runner.nuts*25;
        if(runner.hit) bn::sound_items::hurt.play(0.45);
        else if(runner.lost) bn::sound_items::ui_confirm.play(0.2);
        else if(runner.pickup) bn::sound_items::coin.play(0.4);
        else if(runner.jumped) bn::sound_items::flap.play(0.35);
        else if(runner.cooldown==48) bn::sound_items::ui_confirm.play(0.25);
        if(!hearts || runner.arrived)
        {
            score=500+acorn_score+100*runner.cargo(level);
            finish_run();
            return;
        }
        show_trail();
        if(runner.pickup || runner.hit || runner.lost || runner.floor!=prior_floor || runner.tick%8==0)
        {
            refresh_heart_visibility();
            render_hud();
        }
    }

    void handle_ready()
    {
        if(on_route && (bn::keypad::left_pressed() || bn::keypad::right_pressed()))
        {
            const int count = unlocked_route() + 1;
            route_index = (route_index + (bn::keypad::right_pressed() ? 1 : count - 1)) % count;
            render_ready();
            return;
        }
        if(bn::keypad::b_pressed())
        {
            return_to_title();
            return;
        }
        if(bn::keypad::a_pressed() || bn::keypad::start_pressed())
        {
            current_state = state::playing;
            text_sprites.clear();
            if(on_route) { start_trail(); return; }
            pip->set_scale(bn::fixed(0.75));
            ensure_gates();
            update_playing(bn::keypad::a_pressed());
        }
    }

    void handle_playing()
    {
        if(bn::keypad::start_pressed())
        {
            repeat_armed = false;
            buffered_flap = 0;
            current_state = state::paused;
            bn::music::pause();
            render_pause();
            return;
        }
        if(on_route) advance_trail();
        else update_playing(bn::keypad::a_pressed());
    }

    void handle_paused()
    {
        if(bn::keypad::a_pressed() || bn::keypad::start_pressed())
        {
            current_state = state::playing;
            bn::music::resume();
            text_sprites.clear();
            render_hud();
            refresh_heart_visibility();
        }
        else if(bn::keypad::b_pressed())
        {
            return_to_title();
        }
    }

    void handle_over()
    {
        // Repeated jump, dash and direction inputs can outlive a finish.
        // Keep the result readable, then wait for a neutral frame.
        if(result_delay)
        {
            if(result_delay > 1) --result_delay;
            else if(!bn::keypad::a_held() && !bn::keypad::b_held() && !bn::keypad::start_held() &&
                    !bn::keypad::left_held() && !bn::keypad::right_held()) result_delay=0;
            return;
        }
        if(bn::keypad::a_pressed() || bn::keypad::start_pressed())
        {
            if(on_route && delivered && route_index < 2) ++route_index;
            reset_run(challenge_mode, run_seed, class_index);
            bn::music_items::sprint_loop.play(0.4);
        }
        else if(bn::keypad::b_pressed())
        {
            current_state = state::title;
            hide_all_game_sprites();
            render_title();
        }
    }
}

int main()
{
    bn::core::init();
    bn::bg_palettes::set_transparent_color(bn::color(0, 0, 0));
    saved = load_save();
    deliveries = load_deliveries();
    previous_unlock = flight_unlock();
    current_class = classes[0];

    pip = bn::sprite_items::pip.create_sprite(0, 0);
    pip->set_bg_priority(0);
    text_generator.set_bg_priority(0);
    sky_bg = bn::regular_bg_items::bg_storm_sky.create_bg(0, 0);
    mid_bg = bn::regular_bg_items::bg_storm_mid.create_bg(0, 0);
    tree_bg = bn::regular_bg_items::bg_storm_trees.create_bg(0, 0);
    cloud_bg = bn::regular_bg_items::bg_clouds.create_bg(0, 0);

    for(int i = 0; i < 3; ++i)
    {
        heart_sprites.push_back(bn::sprite_items::ui_heart.create_sprite(-14 + i * 14, -61));
        heart_sprites[i].set_bg_priority(0);
    }
    postbox = bn::sprite_items::postbox.create_sprite(0, 0);
    postbox->set_bg_priority(0);
    for(int i = 0; i < acorn_pool; ++i)
    {
        acorn_sprites.push_back(bn::sprite_items::acorn.create_sprite(0, 0));
        acorn_sprites[i].set_bg_priority(0);
        acorn_sprites[i].set_visible(false);
    }
    for(int i = 0; i < gate_pool; ++i)
    {
        spike_sprites.push_back(bn::sprite_items::spikes.create_sprite(0, 0));
        spike_sprites[i].set_bg_priority(0);
        spike_sprites[i].set_visible(false);
        gate_tops.push_back(bn::sprite_items::storm_fill.create_sprite(0, 0));
        gate_bottoms.push_back(bn::sprite_items::storm_fill.create_sprite(0, 0));
        gate_tops[i].set_bg_priority(0);
        gate_bottoms[i].set_bg_priority(0);
        gate_tops[i].set_visible(false);
        gate_bottoms[i].set_visible(false);
    }

    sky_bg->set_priority(3);
    cloud_bg->set_priority(2);
    mid_bg->set_priority(1);
    tree_bg->set_priority(0);

    hide_all_game_sprites();
    pip->set_visible(true);
    pip->set_position(-94, -38);
    text_generator.set_center_alignment();
    render_title();

    while(true)
    {
        switch(current_state)
        {
            case state::title:
                handle_title();
                if(current_state == state::title)
                {
                    pip->set_tiles(bn::sprite_items::pip.tiles_item(), (frame_counter / 8) % 8);
                    ++frame_counter;
                }
                break;
            case state::code_entry:
                update_code_entry();
                break;
            case state::ready:
                handle_ready();
                break;
            case state::playing:
                handle_playing();
                break;
            case state::paused:
                handle_paused();
                break;
            case state::over:
                handle_over();
                break;
            default:
                current_state = state::title;
                render_title();
                break;
        }
        static state previous = state::over;
        if(previous != current_state)
        {
            bn::bg_palettes::set_fade_intensity(current_state == state::playing ? bn::fixed(0) : bn::fixed(0.65));
            previous = current_state;
        }
        bn::core::update();
        if(current_state == state::playing)
        {
            missed_frames = missed_frames + bn::core::last_missed_frames();
            const int ticks = bn::core::last_cpu_ticks();
            if(ticks > peak_play_ticks) peak_play_ticks = ticks;
        }
        (void) system_random.get();
    }
}
