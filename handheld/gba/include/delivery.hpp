#pragma once

namespace mail
{
    // Pixel coordinates, with feet on the top edge of a landing.
    struct ledge { int x, y, tiles, lift = 0; };
    struct point { int x, y; };
    struct patrol { int left, right, y; };
    enum class job_type { collect, harvest, charge };
    struct plan
    {
        const char* name;
        const char* mission;
        const char* job;
        job_type type;
        int width;
        int quota;
        const ledge* ground;
        int count;
        point box;
        point gems[3];
        point nuts[24];
        point ladders[3]; // top, 64 pixels tall
        point spikes[5];
        patrol barrels[3];
    };

    constexpr ledge ridge[] = {
        {0,132,6},{128,98,2},{224,122,4},{288,82,2},{384,100,3},
        {512,132,5},{544,94,2},{640,61,2},{704,111,4},{864,130,4},
        {928,90,2},{1024,104,3},{1152,128,4}
    };
    constexpr ledge grove[] = {
        {0,136,9},{96,72,4},{288,122,6},{320,58,3},{480,98,4},
        {608,134,7},{672,70,4},{832,105,4},{960,133,5},{1120,99,4},
        {1248,131,5},{1280,90,3}
    };
    constexpr ledge works[] = {
        {0,131,5},{168,105,4},{320,120,2,46},{416,82,4},{576,124,5},
        {768,108,2,48},{864,94,4},{1024,128,5},{1216,119,2,48},
        {1312,85,3},{1440,132,5}
    };

    constexpr plan routes[] = {
        {"1  CANOPY POST", "FIND 2 BLUE GEMS THEN THE BOX", "GEMS", job_type::collect, 1280, 2, ridge, 13, {1248,128},
         {{321,66},{958,114}},
         {{74,116},{114,104},{156,81},{204,87},{256,106},{410,84},{447,82},
          {526,116},{575,78},{623,54},{675,45},{742,95},{810,95},{896,114},
          {1018,77},{1080,87},{1170,112},{1210,112}},
         {},{},{}},
        {"2  ORCHARD RUN", "CLIMB 2 LADDERS + PICK 12 NUTS", "NUTS", job_type::harvest, 1408, 12, grove, 12, {1376,131},
         {},
         {{56,120},{88,120},{146,56},{178,56},{207,56},{239,120},
          {304,106},{370,42},{399,42},{428,106},{499,82},{552,82},
          {640,118},{722,54},{750,54},{782,54},{850,89},{902,89},
          {1010,117},{1068,117},{1176,83},{1264,115},{1312,74},{1354,74}},
         {{119,72},{343,58},{695,70}}, {}, {{625,780,126},{974,1070,125}}},
        {"3  STORM EXPRESS", "B DASH THROUGH 3 GEMS THEN POST", "POWER", job_type::charge, 1600, 3, works, 11, {1568,132},
         {{467,66},{940,78},{1354,69}},
         {{62,115},{140,115},{219,89},{253,89},{344,64},{506,66},{603,108},
          {708,108},{798,54},{888,78},{972,78},{1062,112},{1148,112},
          {1248,63},{1390,69},{1460,116},{1510,116}},
         {},{{88,131},{656,124},{1098,128},{1504,132}},
         {{681,722,116},{1128,1170,120},{1448,1474,124}}}
    };

    constexpr bool valid(const plan& level)
    {
        if(level.box.x + 32 != level.width) return false;
        for(int x = 0; x <= level.width; ++x)
        {
            int visible = 0;
            for(int i = 0; i < level.count; ++i)
                for(int n = 0; n < level.ground[i].tiles; ++n)
                {
                    int left = level.ground[i].x + n * 32;
                    visible += left + 32 > x && left < x + 240;
                }
            for(point ladder : level.ladders)
                if(ladder.x && ladder.x + 16 > x && ladder.x < x+256) visible += 4;
            if(visible > 24) return false;
        }
        return true;
    }
    static_assert(valid(routes[0]) && valid(routes[1]) && valid(routes[2]));
}
