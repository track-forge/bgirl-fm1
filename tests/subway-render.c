/* SPDX-License-Identifier: GPL-3.0-only */
#define BGIRL_SUBWAY_LIGHT_TEST
#define BGIRL_SUBWAY_ROUTE_TEST
#define BGIRL_STAGE_RENDER_MAIN stage_full_main
#include "stage-full-render.c"

#ifdef BGIRL_SUBWAY_SPATIAL_TEST
typedef struct { int kind, id, x, y, xx, yy; unsigned stroke; } observed_rect;
static observed_rect observed[96];
static unsigned observations;
static int observe_geometry;

static void sw_observe_rect(int kind, int id, int x, int y, int xx, int yy)
{
    if (!observe_geometry) return;
    assert(observations < NELEM(observed));
    observed[observations++] = (observed_rect){kind,id,x,y,xx,yy,sw_geometry.count};
}

static observed_rect witness(unsigned start, int kind, int id)
{
    for (unsigned i = start; i < observations; i++)
        if (observed[i].kind == kind && observed[i].id == id)
            return observed[i];
    fprintf(stderr,"Missing spatial witness kind=%d id=%d\n",kind,id);
    abort();
}

static void check_attachments(int h)
{
    unsigned posters = 0, piers = 0, motion = 0;
    observe_geometry = 1;
    subway_seed = 0x106;
    const unsigned bars[] = {20,21,30,34,46,47};
    for (unsigned k = 0; k < NELEM(bars); k++) {
        observed_rect previous = {0};
        int has_previous = 0;
        for (unsigned t = 0; t < 8; t++) {
            uint32_t phase = (bars[k]*SW_BAR+t*4097) % SW_LOOP;
            observations = 0;
            sw_scene(phase,h,sw_journey(phase),sw_encounter_at(0));
            for (unsigned i = 0; i < observations; i++) {
                observed_rect a = observed[i];
                if (a.kind == SW_OBS_FACE && a.x >= 0 && a.xx < 240) {
                    observed_rect f = witness(i,SW_OBS_FRAME,a.id);
                    observed_rect m = witness(i,SW_OBS_MOTIF,a.id);
                    assert(f.x >= a.x && f.xx <= a.xx && f.y >= a.y && f.yy <= a.yy);
                    assert(m.x > f.x && m.xx < f.xx && m.y > f.y && m.yy < f.yy);
                    if (has_previous && abs(a.x-previous.x) < 16) {
                        assert(f.x-previous.xx == a.x-previous.x);
                        assert(m.x-previous.yy == a.x-previous.x);
                        motion++;
                    }
                    previous = (observed_rect){.x=a.x,.xx=f.x,.yy=m.x};
                    has_previous = 1;
                    posters++;
                }
                if (a.kind == SW_OBS_DECK) {
                    observed_rect b = witness(i,SW_OBS_BRACE,a.id);
                    observed_rect p = witness(i,SW_OBS_PIER,a.id);
                    observed_rect s = witness(i,SW_OBS_SHOE,a.id);
                    assert(b.x == p.x && b.y == p.y && b.xx == a.xx && b.yy == a.y);
                    if (s.x >= 0 && s.xx < 240 && s.yy < h) {
                        if (abs(s.y-p.yy) > 1 || s.yy != (78-sw_eye(sw_journey(phase)))*h/100) {
                            fprintf(stderr,"Pier shoe attachment failure: shaft=%d shoe=%d floor=%d\n",
                                    p.yy,s.y,(78-sw_eye(sw_journey(phase)))*h/100);
                            exit(1);
                        }
                        assert(s.x < p.x && p.x < s.xx);
                        piers++;
                    }
                }
            }
        }
    }
    unsigned stairs = 0;
    for (unsigned e=0; e<NELEM(sw_legs); e++) {
        const sw_leg *leg=sw_legs+e;
        const sw_link *link=sw_links+leg->link;
        if (link->treatment != SW_STAIRS) continue;
        for (unsigned step=0; step<=2; step++) {
            unsigned phase=(leg->start+4*step)*(SW_BAR/4)-(step==2);
            observations=0;
            sw_route route=sw_journey(phase);
            sw_scene(phase,h,route,sw_encounter_at(0));
            int x=sw_relative(sw_world_x(sw_ends+link->a),(sw_route){.x=route.x-SW_INSERT});
            observed_rect l = witness(0,SW_OBS_LANDING,x);
            observed_rect first = witness(0,SW_OBS_TREAD,x);
            observed_rect last = first;
            for (unsigned i = 0; i < observations; i++)
                if (observed[i].kind == SW_OBS_TREAD && observed[i].id == x)
                    last = observed[i];
            assert(first.x == l.x && first.y == l.y);
            assert(last.xx == l.xx && last.yy == l.yy);
            assert(l.y == (sw_ends[link->a].floor-route.eye)*h/100);
            stairs++;
        }
    }
    assert(stairs == 12);
    observe_geometry = 0;
    assert(posters && piers && motion);
    printf("Spatial witnesses height=%d posters=%u piers=%u co-motion=%u\n",h,posters,piers,motion);
}
#endif

static uint32_t graph_hash(void)
{
    return fnv(2166136261u,host_screen + graph_y()*240,graph_h()*240*sizeof(uint16_t));
}

static uint32_t readout_hash(void)
{
    uint32_t hash = fnv(2166136261u,host_screen,graph_y()*240*sizeof(uint16_t));
    uint32_t end = (graph_y()+graph_h())*240;
    return fnv(hash,host_screen+end,(240*240-end)*sizeof(uint16_t));
}

static unsigned peak_lights, peak_visited, peak_blended, peak_rows, peak_band_visits;

static void check_light_counts(void)
{
    unsigned lights=0;
    assert(!sw_lighting.overflow);
    for (unsigned i=0; i<SW_LIGHT_LAYERS; i++) {
        assert(sw_lighting.count[i]<=SW_LIGHTS_PER_LEVEL);
        lights+=sw_lighting.count[i];
    }
    if (lights > peak_lights) peak_lights = lights;
}

static void check_light_work(void)
{
    check_light_counts();
    assert(sw_light_work.rows <= 6*CA_FM1_LIGHT_H &&
           sw_light_work.visited <= 6*CA_FM1_LIGHT_W*CA_FM1_LIGHT_H);
    assert(sw_light_work.blended <= sw_light_work.visited);
    assert(sw_light_work.band_visits <= 12);
    if (sw_light_work.rows > peak_rows) peak_rows = sw_light_work.rows;
    if (sw_light_work.visited > peak_visited) peak_visited = sw_light_work.visited;
    if (sw_light_work.blended > peak_blended) peak_blended = sw_light_work.blended;
    if (sw_light_work.band_visits > peak_band_visits) peak_band_visits = sw_light_work.band_visits;
}

static uint32_t subway_frame(uint32_t phase, uint32_t seed)
{
#if !defined(BGIRL_PARENT_VIEWPORT) && !defined(BGIRL_PARENT_SUBWAY)
    /* Absolute waypoint captures intentionally start fresh; travel is
     * exercised independently with consecutive snapshots below. */
    subway_ui.initialized = 0;
#endif
    subway_seed = seed;
    block_party_phase = (uint64_t)phase << 16;
    subway_publish();
    draw(S_ENV);
    check_light_work();
    assert(sw_geometry.count <= SW_CAP);
#ifndef BGIRL_PARENT_SUBWAY
    if (sw_geometry.dropped)
        fprintf(stderr,"seed=%u phase=%u dropped=%u height=%u\n",
                subway_seed,phase,sw_geometry.dropped,graph_h());
    assert(!sw_geometry.dropped);
    assert(sw_geometry.attempted == sw_geometry.count + sw_geometry.clipped);
#endif
    assert(sw_geometry.count > 10);
    return graph_hash();
}

#ifndef BGIRL_PARENT_SUBWAY
static void check_geometry(uint32_t phase)
{
    sw_scene(phase,graph_h(),sw_journey(phase),sw_encounter_at(0));
    check_light_counts();
    if (sw_geometry.dropped)
        fprintf(stderr,"seed=%u phase=%u dropped=%u height=%u\n",
                subway_seed,phase,sw_geometry.dropped,graph_h());
    assert(!sw_geometry.dropped);
    assert(sw_geometry.attempted == sw_geometry.count + sw_geometry.clipped);
}
#endif

#ifdef BGIRL_SUBWAY_SPATIAL_TEST
static uint16_t contact_pixel(int x, int y)
{
    return swap16(host_screen[(graph_y()+y)*240+x]);
}

static void check_rendered_upper_joints(void)
{
    const uint16_t steel = 0x548f, shadow = 0x1928;
    unsigned checked = 0, moving_eye = 0;
    int previous_id = 0, previous_x = -1, moved = 0;
    observe_geometry = 1;
    /* Include the visible end of the ascent and several level waterfront
     * bays. Locate piers with witnesses, but test the composited LCD. */
    for (unsigned frame = 0; frame < 24; frame++) {
        uint32_t phase = 29*SW_BAR + frame*8192;
        int eye = sw_eye(sw_journey(phase));
        observations = 0;
        ui.force = 1;
        subway_frame(phase,0x106);
        int first = 1;
        for (unsigned j = 0; j < observations; j++) {
            observed_rect p = observed[j];
            if (p.kind != SW_OBS_PIER || p.x < 11 || p.x+20 >= 240 || p.y < 0)
                continue;
            /* Probe within the cap and shaft, not at the shared endpoint. */
            int cap = (23-eye)*(int)graph_h()/100;
            int shaft = (28-eye)*(int)graph_h()/100;
            if (cap <= p.y || shaft >= (int)graph_h()) continue;
            /* Reject foreground occlusion with endpoint inks. Require an
             * adjacent open bay, so a solid foreground cannot pass. */
            if (contact_pixel(p.x,cap) != steel ||
                contact_pixel(p.x,shaft) != shadow ||
                contact_pixel(p.x-7,shaft) != steel ||
                contact_pixel(p.x+20,shaft) == steel ||
                contact_pixel(p.x+20,shaft) == shadow) continue;
            for (int row = cap; row <= shaft; row++) {
                uint16_t center = contact_pixel(p.x,row);
                if ((center != steel && center != shadow) ||
                    contact_pixel(p.x-7,row) != steel) {
                    fprintf(stderr,"Pier upper joint raster gap: phase=%u eye=%d x=%d row=%d\n",
                            phase,eye,p.x,row);
                    exit(1);
                }
            }
            moving_eye += eye != 0;
            if (first) {
                moved |= previous_x >= 0 && p.id == previous_id && p.x != previous_x;
                previous_id = p.id;
                previous_x = p.x;
                first = 0;
            }
            checked++;
        }
    }
    observe_geometry = 0;
    assert(checked >= 8 && moving_eye && checked > moving_eye && moved);
    printf("Continuous RGB565 upper pier joints height=%u count=%u shifting-eye=%u\n",
           graph_h(),checked,moving_eye);
}

static uint16_t crossing_pixel(int x, int y)
{
    return swap16(host_screen[(graph_y()+y*graph_h()/100)*240+x]);
}

/* Read the projected jamb at floor-relative rows, excluding wash and
 * text. A full-width room has no on-screen jamb. */
static void door_frame(const char *out, uint32_t seed, int large, const char *kind,
                       unsigned i, uint32_t phase)
{
    ui.force=1;
    subway_frame(phase,seed);
    if (out) {
        char name[64];
        snprintf(name,sizeof name,"%s-%x-%d-%02u",kind,seed,large,i);
        write_ppm(out,"SUBWAY",name);
    }
}

/* Final RGB565, independent of travel HUD, route flags and thresholds. */
static uint16_t test_room_color(unsigned ink)
{
    sw_route route=sw_journey(subway_ui.distance>>1);
    return sw_room_colors[sw_encounter_at(sw_room_visit(route,subway_ui.lap)).venue][ink];
}

static int fully_inside(void)
{
    return crossing_pixel(0,0)==test_room_color(0) && crossing_pixel(239,0)==test_room_color(0) &&
           crossing_pixel(0,98)==test_room_color(1) && crossing_pixel(239,98)==test_room_color(1) &&
           (crossing_pixel(116,88)==test_room_color(2) || crossing_pixel(120,88)==test_room_color(2) ||
            crossing_pixel(124,88)==test_room_color(2));
}

static int check_door_path(const char *out, uint32_t seed, int large)
{
    unsigned first=0, last=0, count=0, moving=0;
    uint32_t previous=0;
    for (unsigned i=0; i<=18*32; i++) {
        uint32_t phase=i*(SW_BAR/32);
        door_frame(NULL,seed,large,"path",i,phase);
        if (!fully_inside()) continue;
        if (!count) first=i;
        if (count && i!=last+1) break;
        last=i;
        count++;
        uint32_t detail=fnv(0,host_screen+(graph_y()+graph_h()*52/100)*240,240*sizeof(uint16_t));
        moving+=previous && detail!=previous;
        previous=detail;
    }
    if (count<8*32 || count>16*32 || moving<count/3) {
        fprintf(stderr,"Warehouse duration/motion raster failure seed=%x large=%d samples=%u motion=%u\n",
                seed,large,count,moving);
        return 1;
    }
    /* Same floor contact along the two independently placed portals;
     * at the east return the distinct pink lintel identifies the exit. */
    const unsigned phases[]={SW_BAR/4, 16*SW_BAR+SW_BAR/2};
    for (unsigned i=0; i<2; i++) {
        door_frame(out,seed,large,i?"out":"in",0,phases[i]);
        int contact=0, jamb=0, open=0;
        for (int x=60; x<180; x++) {
            contact+=crossing_pixel(x,78)==0xfd82;
            jamb+=crossing_pixel(x,44)==0x548f;
            for (int y=40;y<=50;y+=2) {
                int pixel=crossing_pixel(x,y);
                open+=pixel==test_room_color(0) || pixel==test_room_color(2) ||
                      pixel==test_room_color(3);
            }
        }
        if (contact<18 || jamb<4 || open<8 || fully_inside()) {
            fprintf(stderr,"Warehouse portal sill raster failure portal=%u contact=%d jamb=%d open=%d\n",
                    i,contact,jamb,open);
            return 1;
        }
    }
    printf("Warehouse RGB565 seed=%x large=%d complete duration %.3f–%.3f bars; moving samples=%u\n",
           seed,large,(last-first)/32.,(last-first+2)/32.,moving);
    return 0;
}

static int check_door_boundary(const char *out, uint32_t seed, int large)
{
    const unsigned edges[]={5*SW_BAR/4,61*SW_BAR/4};
    for (unsigned i=0; i<NELEM(edges); i++) {
        for (int j=-1; j<=1; j++) {
            door_frame(out,seed,large,i?"out-edge":"in-edge",j+1,edges[i]+j);
            if (!fully_inside()) {
                fprintf(stderr,"Warehouse room boundary raster failure edge=%u offset=%d\n",i,j);
                return 1;
            }
        }
    }
    return 0;
}

static int check_door_wrap(const char *out, uint32_t seed, int large)
{
    /* Similar screen row, but not identity: the porch moves with one
     * world column at the seam. Compare its solid window after aligning. */
    const unsigned phases[]={SW_LOOP-1,0,1};
    uint16_t previous[12][18];
    for (unsigned i=0; i<NELEM(phases); i++) {
        subway_seed=seed;
        subway_ui.active=subway_ui.initialized=1;
        subway_ui.lap=(i!=0);
        subway_ui.distance=2*phases[i];
        BG_SNAPSHOT_STORE(&subway_state,SUB_RUNNING|phases[i]);
        subway_ui.last_word=SUB_RUNNING|phases[i];
        ui.force=1;
        draw_subway();
        if (out) {
            char name[64];
            snprintf(name,sizeof name,"wrap-%x-%d-%02u",seed,large,i);
            write_ppm(out,"SUBWAY",name);
        }
        for (int y=0; y<12; y++) for (int x=0; x<18; x++) {
            uint16_t pixel=crossing_pixel(132+x+(i==0),45+y);
            if (i && pixel!=previous[y][x]) {
                fputs("Warehouse entry visual seam raster failure\n",stderr);
                return 1;
            }
            previous[y][x]=pixel;
        }
    }
    subway_ui.lap=0;
    return 0;
}

/* Keep world position and sway identical while changing the published
 * beat/DROP word. Witness actual wall pixels, never lamp or HUD ink. */
static void warehouse_light_row(uint32_t phase, uint32_t word, int y, int off,
                                uint16_t pixels[SW_WIDTH])
{
    subway_ui.active=subway_ui.initialized=1;
    subway_ui.distance=2*phase;
    subway_ui.last_word=word;
    BG_SNAPSHOT_STORE(&subway_state,word);
    ui.force=1;
    /* Isolate layer 2 from unrelated street/platform wash. */
    sw_light_disabled=off ? 1 : 2;
    draw_subway();
    sw_light_disabled=0;
    check_light_work();
    for (int x=0;x<SW_WIDTH;x++) pixels[x]=crossing_pixel(x,y);
}

static int check_warehouse_lights(int large)
{
    const uint32_t idle=SUB_RUNNING|8192u, beat=SUB_RUNNING;
    uint16_t base[SW_WIDTH], low[SW_WIDTH], pulse[SW_WIDTH], drop[SW_WIDTH];
    assert(graph_h()==220);
    int failed=0;
    for (unsigned seed=0x106;seed<=0x107;seed++) {
        subway_seed=seed;
        uint32_t phase=8*SW_BAR+8192;
        warehouse_light_row(phase,idle,38,1,base);
        warehouse_light_row(phase,idle,38,0,low);
        warehouse_light_row(phase,beat,38,0,pulse);
        warehouse_light_row(phase,beat|SUB_DROP,38,0,drop);
        int lit=0, boosted=0, pink=0;
        for (int x=0;x<SW_WIDTH;x++) if (base[x]==test_room_color(0)) {
            lit+=low[x]!=base[x];
            boosted+=low[x]!=base[x] && (pulse[x]&31)>(low[x]&31);
            pink+=low[x]!=base[x] && (drop[x]>>11)>(pulse[x]>>11) &&
                  (drop[x]&0x7e0)<(pulse[x]&0x7e0);
        }
        if (lit<12 || boosted<6 || pink<6) {
            fprintf(stderr,"Warehouse wall beam raster failure layout=%d seed=%x lit=%d beat=%d DROP=%d\n",
                    large,seed,lit,boosted,pink);
            failed=1;
        }
        const unsigned start[]={47*SW_BAR,61*SW_BAR/4}, end[]={SW_LOOP,17*SW_BAR};
        for (unsigned door=0;door<NELEM(start);door++) {
            int exposed=0, masked=0, leak=0;
            for (phase=start[door];phase<end[door];phase+=SW_BAR/32) {
                for (int y=34;y<=68;y+=2) {
                    warehouse_light_row(phase,beat|SUB_DROP,y,1,base);
                    warehouse_light_row(phase,beat|SUB_DROP,y,0,drop);
                    for (int x=0;x<SW_WIDTH;x++) {
                        if (base[x]==test_room_color(0) && drop[x]!=base[x]) exposed++;
                        if (base[x]==0x1928) {
                            masked++;
                            leak+=drop[x]!=base[x];
                        }
                    }
                }
            }
            if (!exposed || !masked || leak) {
                fprintf(stderr,"Warehouse portal beam occlusion failure layout=%d seed=%x portal=%u open=%d masked=%d leak=%d\n",
                        large,seed,door,exposed,masked,leak);
                failed=1;
            }
            printf("Warehouse RGB565 portal layout=%d seed=%x portal=%u open=%d masked=%d leak=%d\n",
                   large,seed,door,exposed,masked,leak);
        }
        printf("Warehouse RGB565 wall layout=%d seed=%x light=%d beat=%d DROP=%d\n",
               large,seed,lit,boosted,pink);
    }
    return failed;
}

/* Compare complete final paints; locate fixture ink independently of
 * the effects. Pixel coordinates here are LCD rows, not logical room Y. */
static uint16_t warehouse_pixels[2][220][SW_WIDTH];

static void warehouse_paint(uint32_t phase, uint32_t word, int effect, int off, int slot)
{
    subway_ui.active=subway_ui.initialized=1;
    subway_ui.distance=2*phase;
    subway_ui.last_word=word;
    BG_SNAPSHOT_STORE(&subway_state,word);
    ui.force=1;
    sw_light_disabled=effect==0 && off;
#ifdef BGIRL_WAREHOUSE_FAN_WITNESS
    sw_fan_disabled=effect==1 && off;
    sw_emitter_disabled=effect==2 && off;
#endif
    draw_subway();
    sw_light_disabled=0;
#ifdef BGIRL_WAREHOUSE_FAN_WITNESS
    sw_fan_disabled=sw_emitter_disabled=0;
#endif
    check_light_work();
    assert(graph_h()==220 && !sw_geometry.dropped && !sw_lighting.overflow);
    for (unsigned y=0;y<220;y++)
        for (unsigned x=0;x<SW_WIDTH;x++)
            warehouse_pixels[slot][y][x]=swap16(host_screen[(graph_y()+y)*SW_WIDTH+x]);
}

static int warehouse_delta(int x, int y)
{
    return warehouse_pixels[0][y][x]!=warehouse_pixels[1][y][x];
}

static int check_warehouse_attachments(int large, const char *only)
{
    int fail=0;
    for (unsigned seed=0x106;seed<=0x107;seed++) {
        subway_seed=seed;
        if (!strcmp(only,"wash-attach")) {
            unsigned complete=0, edge=0;
            for (unsigned offset=0;offset<SW_BAR;offset+=SW_BAR/16) {
                uint32_t phase=8*SW_BAR+offset;
                int world=sw_journey(phase).x;
                warehouse_paint(phase,SUB_RUNNING|8192,0,1,0);
                warehouse_paint(phase,SUB_RUNNING|8192,0,0,1);
                for (int cell=-1;cell<=5;cell++) {
                    int lens=SW_WIDTH/2-world+128*cell+57;
                    if (lens<-2 || lens>SW_WIDTH+1) continue;
                    const int rows[]={73,77,81};
                    for (unsigned i=0;i<NELEM(rows);i++) {
                        int row=rows[i], first=240,last=-1;
                        for (int x=clamp(lens-22,0,240);x<clamp(lens+23,0,240);x++)
                            if (warehouse_delta(x,row)) {
                                if (first==240) first=x;
                                last=x;
                            }
                        int clipped=lens<12||lens>227;
                        /* Unclipped penumbra centered to half-pixel;
                         * at the LCD edge check the surviving intersection. */
                        int bad=clipped ?
                            ((lens<0 || lens>=240) ? (i==2 && (last<0 ||
                               (lens<0 ? first!=0 : last!=239))) :
                              (last<0 || first>lens || last<lens-1)) :
                            (last<first || abs(first+last+1-2*lens)>1);
                        if (lens>=0 && lens<240) bad|=warehouse_pixels[0][72][lens]!=0xbff6;
                        if (bad) {
                            fprintf(stderr,"Warehouse wash attachment failure seed=%x phase=%u lens=%d row=%d span=%d..%d\n",
                                    seed,phase,lens,row,first,last);
                            fail=1;
                        }
                        if (clipped) edge++;
                        else complete++;
                    }
                }
            }
            assert(complete && edge);
            printf("Wash RGB565 layout=%d seed=%x centered rows=%u edge rows=%u\n",large,seed,complete,edge);
        } else if (!strcmp(only,"fan-attach") || !strcmp(only,"fan-motion")) {
            unsigned mounts=0, near=0, depth=0, moved=0;
            for (unsigned offset=0;offset<SW_BAR;offset+=SW_BAR/8) {
                uint32_t phase=8*SW_BAR+offset;
                int source[SW_WIDTH], count=0;
                warehouse_paint(phase,SUB_RUNNING,2,1,0);
                warehouse_paint(phase,SUB_RUNNING,2,0,1);
                /* The generated deck's bottom contour is at logical Y=77
                 * (LCD row169), directly behind the emitter. Unlike the old
                 * procedural deck, disabling the emitter reveals trim, not
                 * shadow. Locate the five-pixel emitter from its opaque
                 * upper body, then require the source-derived deck rail,
                 * top and right edge in the emitter-off final RGB565 paint.
                 * No cast/geometry telemetry supplies this screen position. */
                for (int x=42;x<198;x++)
                    if (warehouse_pixels[1][167][x]==0xfed0 && warehouse_delta(x,167) &&
                        warehouse_pixels[1][167][x-2]==0xfed0 &&
                        warehouse_pixels[1][167][x+2]==0xfed0 &&
                        warehouse_pixels[0][167][x]==0x1928 &&
                        warehouse_pixels[0][169][x]==test_room_color(2) &&
                        warehouse_pixels[0][129][x]==test_room_color(2) &&
                        warehouse_pixels[0][150][x+19]==test_room_color(2))
                        source[count++]=x;
                mounts+=count;
                for (int direction=0;direction<2;direction++) {
                    uint32_t word=SUB_RUNNING|direction*(SW_BAR/2);
                    warehouse_paint(phase,word,1,1,0);
                    warehouse_paint(phase,word,1,0,1);
                    for (int j=0;j<count;j++) {
                        int x=source[j], n=0, hits=0, opposite=0;
                        for (int k=-3;k<=3;k++) n+=warehouse_delta(x+k,171);
                        for (int ray=-12;ray<=12;ray+=12) {
                            int swing=direction ? 28 : -28;
                            int end=x+swing+ray;
                            int mid=x+(swing+ray)*26/44;
                            hits+=warehouse_delta(end,213) &&
                                  (warehouse_delta(mid-1,195) || warehouse_delta(mid,195) ||
                                   warehouse_delta(mid+1,195));
                            opposite+=warehouse_delta(x-swing+ray,213);
                        }
                        near+=n>0;
                        int on_floor=0;
                        for (int k=-40;k<=40;k++) on_floor+=warehouse_delta(x+k,213);
                        depth+=on_floor>=3;
                        moved+=hits==3 && opposite<3;
                    }
                }
            }
            int bad=!strcmp(only,"fan-motion") ? !mounts || moved!=2*mounts :
                     !mounts || near!=2*mounts || depth!=2*mounts;
            if (bad) fprintf(stderr,"Warehouse %s failure seed=%x mounts=%u contact=%u depth=%u moved=%u\n",
                             only,seed,mounts,near,depth,moved);
            printf("Fan RGB565 layout=%d seed=%x mounts=%u contact=%u depth=%u moved=%u\n",
                   large,seed,mounts,near,depth,moved);
            fail|=bad;
        } else {
            unsigned rays=0, leaks=0;
            const unsigned start[]={47*SW_BAR,61*SW_BAR/4}, end[]={SW_LOOP,17*SW_BAR};
            for (unsigned door=0;door<NELEM(start);door++)
                for (uint32_t phase=start[door];phase<end[door];phase+=SW_BAR/64) {
                    sw_portal p=sw_warehouse_portal(sw_journey(phase));
                    int near=clamp(p.depth,0,32),half=p.width/2+near*5;
                    if (!p.visible || near>=32 || (near>=22 && p.center-half<=0 &&
                        p.center+half>=SW_WIDTH-1)) continue;
                    if (p.exit && p.depth<0) half+=p.depth;
                    warehouse_paint(phase,SUB_RUNNING|phase%SW_BAR,1,1,0);
                    warehouse_paint(phase,SUB_RUNNING|phase%SW_BAR,1,0,1);
                    for (int y=0;y<220;y++) for (int x=0;x<240;x++) if (warehouse_delta(x,y)) {
                        rays++;
                        if (half<0 || x<p.center-half || x>p.center+half ||
                            y<169 || y>213 || (y>=(SW_FLOOR+near)*220/100)) leaks++;
                    }
                }
            if (!rays || leaks) fprintf(stderr,"Warehouse fan-mask failure seed=%x rays=%u leaks=%u\n",seed,rays,leaks);
            printf("Fan portal layout=%d seed=%x rays=%u leaks=%u\n",large,seed,rays,leaks);
            fail|=!rays || leaks;
        }
    }
    return fail;
}

static int check_door_rasters(const char *out, int large, const char *only)
{
    int failed=0;
    if (!only || !strcmp(only,"lights")) failed|=check_warehouse_lights(large);
    const char *witnesses[]={"wash-attach","fan-attach","fan-motion","fan-mask"};
    for (unsigned i=0;i<NELEM(witnesses);i++)
        if (!only || !strcmp(only,witnesses[i])) failed|=check_warehouse_attachments(large,witnesses[i]);
    sw_light_disabled=1;
    for (uint32_t seed=0x106; seed<=0x107; seed++) {
        if (!only || !strcmp(only,"path")) failed|=check_door_path(out,seed,large);
        if (!only || !strcmp(only,"boundary")) failed|=check_door_boundary(out,seed,large);
        if (!only || !strcmp(only,"wrap")) failed|=check_door_wrap(out,seed,large);
    }
    sw_light_disabled=0;
    if (!failed) printf("Door RGB565 center traversal/wrap PASS height=%u\n",graph_h());
    return failed;
}

/* Raster the synthetic scene: its asymmetric sockets are not in the
 * shipping journey, so replay the same primitives without HUD or wash. */
static void raster_fixture(void)
{
    for (unsigned top=0; top<graph_h(); top=cv_end) {
        cv_band(240,graph_h(),T_BG,top);
        cv_oy=0;
        const uint16_t ink[SW_INKS] = {0x3a8c,0xd450,0x548f,0xfd82,0xbff6,0xfc9e,
            0x294c,0x1928,0xcdce,0x54f0,0x8c48,0x22b0,0xa45a};
        for (unsigned i=0; i<sw_geometry.count; i++) {
            sw_stroke r=sw_geometry.stroke[i];
            if (r.ink & SW_FILL)
                cv_rect(r.x0,r.y0,r.x1-r.x0+1,r.y1-r.y0+1,ink[r.ink & ~SW_FILL]);
            else
                cv_line(r.x0,r.y0,r.x1,r.y1,ink[r.ink]);
        }
        cv_blit(0,graph_y());
    }
}

static void check_relocated_grade(void)
{
    sw_endpoint ends[NELEM(sw_ends)];
    memcpy(ends,sw_ends,sizeof ends);
    for (unsigned i=WATER_OVER; i<=WATER_BACK; i++) ends[i].bay+=24;
    /* Also reverse which district is built on each side. The bay midpoint
     * is asymmetric so hardcoding either the old seam or the bay fails. */
    ends[WATER_OVER].place=ends[WATER_BACK].place=SW_STREET;
    ends[STREET_WEST].place=ends[STREET_EAST].place=SW_WATERFRONT;
    ends[WATER_OVER].x+=8;
    const sw_district_reach reach={440,1232,SW_WATERFRONT};
    assert(sw_valid_districts(&reach,ends,sw_links,NELEM(sw_links)));
    for (unsigned seam_id=WEST_PIER; seam_id<=EAST_PIER; seam_id++) {
        const sw_link *link=sw_links+seam_id;
        int last=-1;
        for (int reverse=0; reverse<2; reverse++) {
            int from=sw_world_x(ends+(reverse?link->b:link->a));
            int to=sw_world_x(ends+(reverse?link->a:link->b));
            for (int q=0; q<=4; q++) {
                sw_route route={ends[reverse?link->b:link->a].place,ends[reverse?link->a:link->b].place,
                                q*SW_BAR/4,from+(to-from)*q/4,0,NULL};
                uint32_t walk=route.x*(SW_BAR/SW_WALK);
                int seam=(seam_id==WEST_PIER?708:964)+120-route.x;
                int street_left=seam_id==WEST_PIER ? 0 : seam;
                int street_right=seam_id==WEST_PIER ? seam : 240;
                sw_scene(0,graph_h(),sw_journey(0),sw_encounter_at(0)); /* cache art and camera */
                sw_geometry.count=sw_geometry.attempted=sw_geometry.clipped=sw_geometry.dropped=0;
                memset(&sw_lighting,0,sizeof sw_lighting);
                sw_districts(&reach,ends,sw_links,NELEM(sw_links),route,walk & (16u*SW_BAR-1),walk);
                if (!sw_lighting.count[1] || !sw_lighting.count[2] ||
                    sw_lighting.left[1]!=street_left || sw_lighting.right[1]!=street_right ||
                    sw_lighting.left[2]!=(seam_id==WEST_PIER ? seam : 0) ||
                    sw_lighting.right[2]!=(seam_id==WEST_PIER ? 240 : seam)) {
                    fprintf(stderr,"Relocated grade ownership failure: seam=%d reverse=%d\n",seam,reverse);
                    abort();
                }
                sw_domain(0,240);
                sw_grade_gate(ends+link->a,ends+link->b,link,route);
                raster_fixture();
                assert(crossing_pixel(seam,10)==0x1928);
                assert(crossing_pixel(seam-25,23)==0x548f);
                assert(crossing_pixel(seam+25,23)==0x548f);
                assert(crossing_pixel(seam,78)==0xfd82);
                if (q) assert(reverse ? seam>last : seam<last);
                last=seam;
            }
        }
    }
    puts("Relocated grade district dispatch, clip and cover in both directions PASS");
}

/* Full-resolution scene raster, without HUD and light wash. The platform
 * foreground and stair aperture legitimately overpaint the rear wall;
 * outside those domains every exposed column must carry architectural ink. */
static int cutaway_pixel(int x, int y)
{
    return swap16(host_screen[(graph_y()+y)*240+x]);
}

static int check_cutaway(void)
{
    const unsigned seeds[]={0x106,0x107};
    const struct { const char *name; int lo,hi; uint16_t ink,detail; } band[]={
        {"tile", -72,-36,0xcdce,0x8c48},
        {"lower tile", -35,-15,0x54f0,0x8c48},
        {"mortar", -14,-1,0x3a8c,0},
        {"slab", 0,3,0x548f,0},
        {"foundation", 4,21,0x1928,0x3a8c},
    };
    int h=graph_h();
    for (unsigned i=0; i<NELEM(sw_legs); i++) {
        const sw_leg *leg=sw_legs+i;
        const sw_link *link=sw_links+leg->link;
        if (link->treatment!=SW_STAIRS) continue;
        const sw_endpoint *a=sw_ends+link->a, *b=sw_ends+link->b;
        const sw_endpoint *lower=a->layer==SW_LOWER ? a : b;
        unsigned start=leg->start*SW_BAR/4, end=leg->end*SW_BAR/4;
        for (unsigned k=0; k<NELEM(seeds); k++) {
            unsigned coverage[NELEM(band)]={0}, joins[2]={0}, seams=0, treads=0, wells=0, motion=0, level=0;
            int previous_x=-1,previous_y=-1;
            subway_seed=seeds[k];
            for (int j=-2; j<=34; j++) {
                unsigned phase=(int)start+(int)(end-start)*j/32;
                sw_route route=sw_journey(phase);
                int floor=lower->floor-route.eye;
                int ax=120+sw_route_x(a)-route.x, bx=120+sw_route_x(b)-route.x;
                int ay=a->floor-route.eye, by=b->floor-route.eye;
                int left,right;
                sw_platform_bounds((sw_route){.x=route.x-SW_INSERT},&left,&right);
                sw_scene(phase,h,route,sw_encounter_at(0));
                assert(!sw_geometry.dropped);
                raster_fixture();
                level+=route.eye==0;
#define WITNESS(name,x,y,expected,detail) do { \
    int px=(x), py=(y), got=cutaway_pixel(px,py); \
    if (got!=(expected) && (!(detail) || got!=(detail))) { \
        fprintf(stderr,"Cutaway %s link=%u large=%d seed=%#x phase=%u x=%d y=%d got=%04x expected=%04x\n", \
                name,leg->link,!!(ui_prefs & PREF_LARGE),seeds[k],phase,px,py,got,(unsigned)(expected)); \
        return 1; \
    } \
} while (0)
                for (unsigned n=0; n<NELEM(band); n++) {
                    int top=(floor+band[n].lo)*h/100, bottom=(floor+band[n].hi)*h/100;
                    for (int y=top<0?0:top; y<h && y<=bottom; y++)
                    for (int x=0; x<240; x++) {
                        if ((x>=left && x<right) || (x>=ax-SW_LANDING && x<=bx+SW_LANDING))
                            continue;
                        WITNESS(band[n].name,x,y,band[n].ink,band[n].detail);
                        coverage[n]+=cutaway_pixel(x,y)==band[n].ink;
                        seams+=n==0 && cutaway_pixel(x,y)==0x8c48;
                    }
                }
                for (int side=0; side<2; side++) {
                    int x=side?bx:ax, y=side?by:ay, out=side?1:-1;
                    const char *name=(side ? b : a)==lower ? "lower join" : "upper join";
                    int top=(y-15)*h/100, bottom=y*h/100;
                    if (x+out*8<0 || x+out*8>=240 || x<0 || x>=240) continue;
                    if (top>=0 && top<h)
                        for (int d=0; d<=8; d++) WITNESS(name,x+out*d,top,0xbff6,0);
                    for (int row=top+1; row<=bottom && row<h; row++)
                        if (row>=0) WITNESS(name,x,row,0xbff6,0);
                    if (bottom>=0 && bottom<h) WITNESS(name,x+out*4,bottom,0xfd82,0);
                    joins[side]+=top>=0 && bottom<h;
                }
                for (int step=0; step<8; step++) {
                    int x=ax+(bx-ax)*step/8+2;
                    int p=ay+(by-ay)*step/8;
                    int y=(p-5)*h/100, tread=p*h/100;
                    if (x<0 || x>=240) continue;
                    if (tread>=0 && tread<h) {
                        WITNESS("tread",x,tread,0xfd82,0);
                        treads++;
                    }
                    if (y>=0 && y<h) {
                        WITNESS("open well",x,y,0x1928,0);
                        wells++;
                        if (step==4) {
                            motion+=previous_x>=0 && previous_x!=x && previous_y!=y;
                            previous_x=x; previous_y=y;
                        }
                    }
                }
#undef WITNESS
            }
            for (unsigned n=0;n<NELEM(band);n++) assert(coverage[n]);
            if (!seams) {
                fprintf(stderr,"Cutaway tile joints missing link=%u seed=%#x\n",leg->link,seeds[k]);
                return 1;
            }
            assert(joins[0] && joins[1] && treads && wells && motion && level);
            printf("Cutaway link=%u seed=%#x large=%d bands=%u/%u/%u/%u/%u joins=%u/%u treads=%u wells=%u moving=%u level=%u height=%d\n",
                   leg->link,seeds[k],!!(ui_prefs & PREF_LARGE),coverage[0],coverage[1],
                   coverage[2],coverage[3],coverage[4],joins[0],joins[1],treads,wells,motion,level,h);
        }
    }
    return 0;
}

static void check_landmark_masks(void)
{
    sw_light_disabled=1;
    unsigned bridges=0;
    for (unsigned i=2; i<NELEM(sw_legs); i++) {
        const sw_leg *leg=sw_legs+i;
        const sw_link *link=sw_links+leg->link;
        const sw_endpoint *a=sw_ends+link->a, *b=sw_ends+link->b;
        unsigned start=leg->start*SW_BAR/4, end=leg->end*SW_BAR/4;
        for (unsigned j=0; j<=8; j++) {
            unsigned phase=start+(end-start)*j/8;
            sw_route route=sw_journey(phase);
            ui.force=1;
            subway_frame(phase,0x107);
            if (link->treatment==SW_GRADE) {
                int x=120+(sw_route_x(a)+sw_route_x(b))/2-route.x;
                assert(crossing_pixel(x,10)==0x1928);
                assert(crossing_pixel(x-25,23)==0x548f);
                assert(crossing_pixel(x+25,23)==0x548f);
                assert(crossing_pixel(x,78)==0xfd82);
                assert(crossing_pixel(x,92)==0x548f);
                bridges++;
            }
        }
    }
    sw_light_disabled=0;
    assert(bridges==18);
    printf("RGB565 solid bridge sections=%u height=%u\n",bridges,graph_h());
}

static void check_rendered_contacts(void)
{
    /* Mid-bay frames place the witnesses below the sign and leave at
     * least one support clear of the stair mask. Sample RGB565 after
     * light replay and all foreground layers, not just queued geometry. */
    unsigned visible = 0;
    observe_geometry = 1;
    for (unsigned frame = 0; frame < 8; frame++) {
        observations = 0;
        ui.force = 1;
        subway_frame(30*SW_BAR + frame*4096,0x106);
        for (unsigned j = 0; j < observations; j++) {
            observed_rect a = observed[j];
            if (a.kind != SW_OBS_SHOE || a.x < 0 || a.xx >= 240 ||
                a.yy+1 >= (int)graph_h()) continue;
            int x = a.x+2, row = graph_y()+a.yy;
            uint16_t shoe = swap16(host_screen[row*240+x]);
            uint16_t walk = swap16(host_screen[(row+1)*240+x]);
            if (shoe == 0x548f && walk == 0x3a8c)
                visible++;
        }
    }
    observe_geometry = 0;
    assert(visible >= 8);
    printf("Unoccluded RGB565 shoe/walk samples height=%u count=%u\n",graph_h(),visible);
}
#endif

static void advance_song_to(uint32_t phase)
{
    for (unsigned block = 0; block < 20000 && (block_party_phase >> 16) < phase; block++)
        events_block(32);
    assert(song.playing && chain.running && (block_party_phase >> 16) >= phase);
    subway_publish();
}

static void check_section_accent(const char *out, int large)
{
    chain.config.count = 2;
    chain.config.row[0] = (chain_row_t){
        {0, CHAIN_SILENT, CHAIN_SILENT, CHAIN_SILENT, CHAIN_SILENT, CHAIN_SILENT}, 3
    };
    chain.config.row[1] = chain.config.row[0];
    chain.source[0].timing[0][0] = 12;
    chain.source[0].timing[0][P_SDIV - P_SLEN] = CHAIN_SIL_DIV;
    chain.source[0].timing[0][P_SSWING - P_SLEN] = 0;
    chain.source[0].qnt[0] = 1;
    song.g[G_CLOCK] = 0;
    song.g[G_SWING] = 0;
    chain.armed = 1;
    seq_start();
    subway_publish();
    assert(BG_SNAPSHOT_LOAD(&subway_state) & SUB_SECTION);

    /* Two repeats and a global bar boundary must not retrigger the cue. */
    advance_song_to(65536);
    assert(chain.row == 0 && chain.remaining == 2);
    assert(!(BG_SNAPSHOT_LOAD(&subway_state) & SUB_SECTION));
    advance_song_to(65536 + 35000);
    assert(chain.row == 0 && chain.remaining == 1);
    assert(!(BG_SNAPSHOT_LOAD(&subway_state) & SUB_SECTION));

    /* No draws until after row entry, which is a quarter into bar 2. */
    advance_song_to(2*65536 + 18500);
    assert(chain.row == 1 && chain.remaining == 3);
    uint32_t word = BG_SNAPSHOT_LOAD(&subway_state);
    assert((word & (SUB_SECTION | SUB_DROP)) == SUB_SECTION);
    draw(S_ENV);
    uint32_t accented = graph_hash();
    write_ppm(out,"SUBWAY",large?"large-section":"normal-section");
    BG_SNAPSHOT_STORE(&subway_state, word & ~SUB_SECTION);
    draw(S_ENV);
    uint32_t plain = graph_hash();
    assert(plain != accented); /* Same camera, different lighting. */
#if !defined(BGIRL_PARENT_VIEWPORT) && !defined(BGIRL_PARENT_SUBWAY)
    BG_SNAPSHOT_STORE(&subway_state, (word & ~SUB_SECTION) | SUB_DROP);
    draw(S_ENV);
    assert(graph_hash() != plain);
#endif
    advance_song_to(2*65536 + 25000);
    assert(chain.row == 1 && !(BG_SNAPSHOT_LOAD(&subway_state) & SUB_SECTION));
#if !defined(BGIRL_PARENT_VIEWPORT) && !defined(BGIRL_PARENT_SUBWAY)
    assert(chain_drop_turn(1));
    advance_song_to(3*65536 + 1000);
    assert(BG_SNAPSHOT_LOAD(&subway_state) & SUB_DROP);
    draw(S_ENV);
    write_ppm(out,"SUBWAY",large?"large-drop":"normal-drop");
#endif
    seq_stop();
}

#if !defined(BGIRL_PARENT_VIEWPORT) && !defined(BGIRL_PARENT_SUBWAY)
static void clock_and_travel(void)
{
    for (unsigned rate = 0; rate <= 2; rate++) {
        subway_ui.rate = rate;
        subway_ui.active = subway_ui.initialized = 0;
        uint32_t base = SUB_PHASE_MASK - 34u;
        uint32_t epoch = 1u << 25;
        subway_observe(epoch | SUB_RUNNING | base);
        uint32_t start = subway_ui.distance;
        for (unsigned i = 1; i <= 101; i++)
            subway_observe(epoch | SUB_RUNNING | ((base + i) & SUB_PHASE_MASK));
        uint32_t dense = subway_ui.distance;
        assert(dense == ((start + (101u << rate)) % SW_DISTANCE_PERIOD));
        subway_ui.active = subway_ui.initialized = 0;
        subway_observe(epoch | SUB_RUNNING | base);
        subway_observe(epoch | ((base + 101u) & SUB_PHASE_MASK)); /* terminal partial */
        assert(subway_ui.distance == dense);
        subway_observe((2u << 25) | SUB_RUNNING | 19u);
        assert(subway_ui.distance == dense); /* restart at nonzero phase */
        subway_ui.active=subway_ui.initialized=0;
        subway_observe(epoch|SUB_RUNNING|37u);
        uint32_t long_start=subway_ui.distance;
        subway_observe(epoch|SUB_RUNNING|36u); /* maximum unambiguous modular delta */
        assert(subway_ui.distance==(long_start+(SUB_PHASE_MASK<<rate))%SW_DISTANCE_PERIOD);
        subway_ui.distance=dense;
        subway_ui.last_word=(2u<<25)|SUB_RUNNING|19u;
        subway_hide();
        subway_observe((2u << 25) | SUB_RUNNING | 10119u);
        assert(subway_ui.distance == dense); /* no hidden catch-up */
    }

    /* Arrivals are distance crossings, not the current musical bar, and
     * returning to HOME after one must not synthesize a second cue. */
    subway_hide();
    subway_ui.initialized = 0;
    subway_ui.rate = 1;
    subway_observe(SUB_RUNNING | (30*SW_BAR-1));
    assert(!subway_ui.entry);
    subway_observe(SUB_RUNNING | 30*SW_BAR);
    assert(subway_ui.entry && sw_journey(subway_ui.distance >> 1).place == SW_WATERFRONT);
    subway_hide();
    subway_observe(SUB_RUNNING | 31*SW_BAR);
    assert(!subway_ui.entry && subway_ui.distance == 60*SW_BAR);

    song.g[G_CLOCK] = 1;
    events_block(32);
    midi_clock_transport(0xfa,fm1_ms); events_block(32); subway_publish();
    subway_ui.active = subway_ui.initialized = 0;
    ui_draw();
    uint32_t distance = subway_ui.distance;
    midi_clock_pulse(fm1_ms);
    fm1_ms += 22; midi_clock_pulse(fm1_ms); events_block(32); subway_publish();
    ui_draw();
    assert(subway_ui.distance > distance);
    distance = subway_ui.distance;
    fm1_ms += 501; events_block(32); subway_publish();
    ui_draw();
    assert(!song.playing && subway_ui.distance == distance);
    midi_clock_transport(0xfb,fm1_ms); events_block(32); subway_publish(); ui_draw();
    assert(song.playing && subway_ui.distance == distance);
    midi_clock_pulse(fm1_ms);
    fm1_ms += 22; midi_clock_pulse(fm1_ms); events_block(32); subway_publish(); ui_draw();
    assert(subway_ui.distance > distance);
    song.g[G_CLOCK] = 0;
    events_block(32); subway_publish();
}

static void check_panel(const char *out, int large)
{
    stage_setup(0); pal(UI_STUDIO_INDEX);
    ui_home_view = HV_SUBWAY;
    ui_prefs = large ? PREF_LARGE : 0;
    song.playing = 0;
    subway_seed = 0x106;
    subway_ui.rate = 1;
    subway_ui.overlay = subway_ui.active = subway_ui.initialized = 0;
    subway_publish();
    draw(S_ENV);
    assert(graph_y() == 0 && graph_h() == 220);
    assert(swap16(host_screen[220*240+239]) == T_TEXT);
    static uint16_t before[240*240];
    memcpy(before,host_screen,sizeof before);
    uint32_t bpm = song.g[G_BPM];
    uint32_t musical = stage_state();
    proj_kept_now();
    ui.ml.on = 1;
    uint32_t learn = fnv(0,&ui.ml,sizeof ui.ml);
    for (uint32_t k = 1; k < 4; k++) turn(EN_K1+k,4);
    assert(subway_ui.rate == 1 && !subway_ui.overlay);
    turn(EN_K1,INT32_MAX >> 2);
    assert(subway_ui.rate == 2 && subway_ui.overlay);
    assert(memcmp(before,host_screen,sizeof before));
    assert(readout_hash() == fnv(2166136261u,before+220*240,20*240*sizeof(uint16_t)));
    write_ppm(out,"SUBWAY",large?"large-speed":"normal-speed");
    uint32_t changed = subway_ui.changed_ms;
    turn(EN_K1,1);
    assert(subway_ui.changed_ms == changed);
    fm1_ms = changed + 999; ui_draw(); assert(subway_ui.overlay);
    fm1_ms++; ui_draw();
    assert(!subway_ui.overlay && !memcmp(before,host_screen,sizeof before));
    write_ppm(out,"SUBWAY",large?"large-expired":"normal-expired");
    assert(song.g[G_BPM] == bpm && stage_state() == musical && fnv(0,&ui.ml,sizeof ui.ml) == learn);
    assert(!proj_changed());
    ui.ml.on = 0;

    fm1_ms = UINT32_MAX - 25;
    turn(EN_K1,-1);
    assert(subway_ui.rate == 1 && subway_ui.overlay);
    turn(EN_K1,-1);
    assert(subway_ui.rate == 0 && subway_ui.overlay);
    fm1_ms = subway_ui.changed_ms + 999; ui_draw(); assert(subway_ui.overlay);
    fm1_ms++; ui_draw(); assert(!subway_ui.overlay);
    btn_down(B_LFO); frame();
    turn(EN_K1,1); turn(EN_K2,1);
    btn_up(B_LFO); frame();
    assert(ui.home && subway_ui.rate == 0 && !subway_ui.overlay && !mom.n);
    turn(EN_K1,1);
    hold(B_HOME);
    assert(ui.menu && !subway_ui.overlay);
    btn_down(B_HOME); frame(); btn_up(B_HOME);
    host_enc[panel.enc[EN_K1]] += panel.dir[EN_K1];
    frame();
    assert(!ui.menu && subway_home() && subway_ui.rate == 1 && !subway_ui.overlay);
    turn(EN_K1,1);
    press(B_ENV);
    assert(!ui.home && !subway_ui.overlay);
    press(B_HOME);
    assert(subway_home() && !subway_ui.overlay && subway_ui.rate == 2);
    assert(!memcmp(before,host_screen,sizeof before));

    turn(EN_K1,-1);
    assert(subway_ui.overlay);
    cin_bars = 1;
    transport_req = 1;
    events_block(32);
    assert(seq_counting());
    frame();
    turn(EN_K1,1);
    assert(!subway_ui.overlay && !subway_ui.active && subway_ui.rate == 1);
    transport_req = 2;
    events_block(32); subway_publish();
    assert(!seq_counting());
    frame();
    assert(subway_ui.active && !subway_ui.overlay);
    turn(EN_K1,1);

    ui.confirm = CF_CLEAR_MOTION;
    ui.force = 1;
    frame();
    turn(EN_K1,-1);
    press(B_OCTDN);
    assert(subway_home() && !subway_ui.overlay && subway_ui.rate == 2);

    stop_transport();
    menu_put(MI_SCROFF,1);
    fm1_ms = scrn.idle + 6u * 60000u;
    ui_draw();
    assert(scrn.st == SCR_OFF);
    turn(EN_K1,-1);
    frames(400);
    assert(scrn.st == SCR_ON && subway_ui.rate == 2 && !subway_ui.overlay);

    TSEL->p[P_SLEN] = 32;
    uint32_t no_bank_playhead = readout_hash();
    song.playing = 1;
    TSEL->seq_idx = 19;
    ui_draw();
    assert(readout_hash() != no_bank_playhead);
    uint32_t offbank = readout_hash();
    ui.bank = 1;
    ui_draw();
    assert(readout_hash() != offbank);
    assert(swap16(host_screen[236*240+106]) == T_TEXT);
    write_ppm(out,"SUBWAY",large?"large-playing-bank2":"normal-playing-bank2");
    assert(rec_on(TSEL));
    musical = stage_state();
    turn(EN_K1,-1);
    for (unsigned k = 1; k < 4; k++) turn(EN_K1+k,1);
    assert(stage_state() == musical && subway_ui.overlay);
    subway_ui.overlay = 0;
    clock_and_travel();

    ui_home_view = HV_SCOPE;
    frame();
    int16_t *value;
    (void)home_param(0,&value);
    int16_t original = *value;
    turn(EN_K1,1);
    if (*value == original) turn(EN_K1,-1);
    assert(*value != original);
}
#endif

static void check_light_pixels(int large)
{
    static uint16_t unlit[240*240];
    static const uint32_t phases[] = {47u<<16, 16*SW_BAR+182598, 19u<<16,
                                     21u<<16, 23u<<16, 28u<<16, 29u<<16,
                                     30u<<16, 31u<<16, 34u<<16, 35u<<16, 6u<<16};
    unsigned lit_pixels[SW_LIGHT_LAYERS] = {0,0}, edge = 0, cross_band = 0;
    unsigned palettes = 0, platform_strengths = 0;
    for (unsigned palette = 0; palette < NPALETTES; palette++) {
        stage_setup(0);
        pal(palette);
        ui_home_view = HV_SUBWAY;
        ui_prefs = large ? PREF_LARGE : 0;
        song.playing = 1;
        subway_ui.rate = 1;
        unsigned changed_under_theme = 0;
        for (unsigned k = 0; k < NELEM(phases); k++) {
            ui.force = 1;
            sw_light_disabled = 1;
            subway_frame(phases[k],0x106);
            memcpy(unlit,host_screen,sizeof unlit);
            uint32_t geometry = fnv(1,sw_geometry.stroke,sw_geometry.count*sizeof(sw_stroke));
            ui.force = 1;
            sw_light_disabled = 0;
            subway_frame(phases[k],0x106);
            assert(geometry == fnv(1,sw_geometry.stroke,sw_geometry.count*sizeof(sw_stroke)));
            for (unsigned layer = 0; layer < SW_LIGHT_LAYERS; layer++) {
                for (unsigned j = 0; j < sw_lighting.count[layer]; j++) {
                    ca_fm1_light l = sw_lighting.light[layer][j];
                    if (!layer) platform_strengths |= 1u << l.strength;
                    edge |= l.x < 0 || l.x + l.w > 240;
                    for (unsigned cut = CV_ROWS; cut < graph_h(); cut += CV_ROWS)
                        cross_band |= l.y < (int)cut && l.y + l.h > (int)cut;
                }
            }
            for (unsigned pass = 0; pass < SW_LIGHT_LAYERS; pass++) {
                for (unsigned top = 0; top < graph_h(); top = cv_end) {
                    cv_band(240,graph_h(),0,top);
                    cv_oy = 0;
                    /* Mask only geometry drawn AFTER this light layer. */
                    for (unsigned j = sw_lighting.before[pass]; j < sw_geometry.count; j++) {
                        sw_stroke s = sw_geometry.stroke[j];
                        if ((s.y0 < top && s.y1 < top) || (s.y0 >= cv_end && s.y1 >= cv_end)) continue;
                        if (s.ink & SW_FILL)
                            cv_rect(s.x0,s.y0,s.x1-s.x0+1,s.y1-s.y0+1,0xffff);
                        else
                            cv_line(s.x0,s.y0,s.x1,s.y1,0xffff);
                    }
                    for (unsigned y = top; y < cv_end; y++) for (unsigned x = 0; x < 240; x++) {
                        unsigned at = (y+graph_y())*240+x;
                        int layer = -1;
                        unsigned alpha = 0;
                        uint16_t tint = 0;
                        for (unsigned a = 0; a < SW_LIGHT_LAYERS; a++) {
                            if ((!a && y < sw_lighting.platform_top) || x<sw_lighting.left[a] || x>=sw_lighting.right[a]) continue;
                            for (unsigned j = 0; j < sw_lighting.count[a]; j++) {
                                ca_fm1_light light = sw_lighting.light[a][j];
                                unsigned coverage = ca_fm1_light_alpha(light,x,y);
                                if (!coverage) continue;
                                assert(layer < 0); /* Neither adjacent bays nor levels overlap. */
                                layer = a;
                                alpha = coverage;
                                tint = light.tint;
                            }
                        }
                        if (layer != (int)pass && (layer >= 0 || pass)) continue;
                        uint16_t expected = unlit[at];
                        if (alpha && !cv_px[(y-top)*240+x] && !(x >= 4 && x < 114 && y >= 4 && y < 22)) {
                            if (palette == UI_GREY_INDEX || palette == UI_BW_INDEX)
                                tint = bp_luma(T_BG) < 85 ? 0xbdf7 : 0x6b4d;
                            uint16_t old = swap16(expected);
                            unsigned inv = 15-alpha;
                            unsigned r = ((old >> 11)*inv+(tint >> 11)*alpha+7)/15;
                            unsigned g = (((old >> 5)&63)*inv+((tint >> 5)&63)*alpha+7)/15;
                            unsigned b = ((old&31)*inv+(tint&31)*alpha+7)/15;
                            expected = swap16((r << 11) | (g << 5) | b);
                        }
                        assert(host_screen[at] == expected);
                        if (expected != unlit[at]) {
                            lit_pixels[pass]++;
                            changed_under_theme++;
                        }
                    }
                }
            }
            unsigned below = (graph_y()+graph_h())*240;
            assert(!memcmp(host_screen+below,unlit+below,sizeof unlit-below*sizeof unlit[0]));
        }
        palettes += changed_under_theme > 100;
    }
    assert(platform_strengths == ((1u << 2) | (1u << CA_FM1_LIGHT_ALPHA)));
    assert(palettes == NPALETTES && edge && cross_band && lit_pixels[0] && lit_pixels[1] && lit_pixels[2]);
    printf("Light masks large=%d themes=%u platform=%u street=%u edge=%u cross_band=%u\n",
           large,palettes,lit_pixels[0],lit_pixels[1],edge,cross_band);
}

static int check_route(void)
{
    sw_endpoint ends[NELEM(sw_ends)];
    memcpy(ends,sw_ends,sizeof ends);
#ifdef BGIRL_SUBWAY_ROUTE_NEGATIVE_CONTROL
    ends[WATER_OVER].floor++;
    if (sw_validate(ends,NELEM(ends),sw_links,NELEM(sw_links),sw_legs,NELEM(sw_legs))==SW_CONTACT) {
        fputs("Broken connection: grade floor contact mismatch\n",stderr);
        return 1;
    }
    abort();
#else
    assert(sw_validate(ends,NELEM(ends),sw_links,NELEM(sw_links),sw_legs,NELEM(sw_legs))==SW_VALID);
    ends[ROOM_DOOR].facing=1;
    assert(sw_validate(ends,NELEM(ends),sw_links,NELEM(sw_links),sw_legs,NELEM(sw_legs))==SW_FACING);
    ends[ROOM_DOOR]=sw_ends[ROOM_DOOR];
    ends[ROOM_DOOR].width=0;
    assert(sw_validate(ends,NELEM(ends),sw_links,NELEM(sw_links),sw_legs,NELEM(sw_legs))==SW_APERTURE);
    ends[ROOM_DOOR]=sw_ends[ROOM_DOOR];
    ends[ROOM_DOOR].owner=SW_PIER;
    assert(sw_validate(ends,NELEM(ends),sw_links,NELEM(sw_links),sw_legs,NELEM(sw_legs))==SW_ENDPOINT);
    for (unsigned i=0; i<NELEM(sw_legs); i++) {
        const sw_leg *leg=sw_legs+i;
        const sw_link *link=sw_links+leg->link;
        const sw_endpoint *a=sw_ends+(leg->reverse?link->b:link->a);
        const sw_endpoint *b=sw_ends+(leg->reverse?link->a:link->b);
        unsigned start=leg->start*SW_BAR/4, end=leg->end*SW_BAR/4;
        sw_route entry=sw_journey(start), mid=sw_journey((start+end)/2), arrival=sw_journey(end);
        assert(entry.place==a->place && entry.x==sw_route_x(a) && entry.eye==a->floor-SW_FLOOR);
        assert(mid.leg==leg && mid.place==a->place && mid.target==b->place);
        assert(mid.progress==SW_BAR/2 && mid.eye==(a->floor+b->floor)/2-SW_FLOOR);
        assert(arrival.place==b->place && arrival.x==sw_route_x(b) && arrival.eye==b->floor-SW_FLOOR);
        const unsigned bounds[]={start,end};
        for (unsigned j=0; j<NELEM(bounds); j++) {
            sw_route p=sw_journey(bounds[j]-1), q=sw_journey(bounds[j]), r=sw_journey(bounds[j]+1);
            assert(abs(p.x-q.x)<=1 && abs(q.x-r.x)<=1);
            assert(abs(p.eye-q.eye)<=1 && abs(q.eye-r.eye)<=1);
        }
    }
    assert(sw_journey(SW_LOOP).place==SW_STREET && sw_journey(SW_LOOP).x==0);
    assert(SW_ROUTE_WORLD-sw_journey(SW_LOOP-1).x<=1);
    assert(sw_valid_districts(&sw_reach,sw_ends,sw_links,NELEM(sw_links)));
    puts("Authored graph and route boundary continuity PASS");
    return 0;
#endif
}

/* Drive the real UI paint gate at ordinary tempo across both wraps.
 * Full route captures do not reset the observer between frames. */
static void capture_warehouse(const char *out, unsigned seed)
{
    unsigned offset=45*SW_BAR;
    for (unsigned large=0; large<2; large++) {
        stage_setup(0); pal(UI_STUDIO_INDEX);
        ui_home_view=HV_SUBWAY;
        ui_prefs=large?PREF_LARGE:0;
        subway_ui.rate=1;
        subway_ui.overlay=subway_ui.active=subway_ui.initialized=0;
        subway_seed=seed;
        unsigned frames=0, prior=subway_graph.paints;
        char path[512];
        snprintf(path,sizeof path,"%s/%s-times.csv",out,large?"large":"normal");
        FILE *timing=fopen(path,"w");
        assert(timing);
        fprintf(timing,"frame,ms,musicBar,routeBar,height,paint,seed,lap,visit,world,venue,raven,rate\n");
        for (unsigned ms=0; ms<=130000; ms+=67) {
            uint32_t phase=offset+(uint64_t)ms*SW_BAR*128u/(4*60000);
            fm1_ms=ms;
            BG_SNAPSHOT_STORE(&subway_state,SUB_RUNNING|(phase&SUB_PHASE_MASK));
            draw_subway();
            assert(subway_ui.distance==2*(phase%SW_LOOP));
            assert(subway_ui.lap==phase/SW_LOOP);
            sw_route route=sw_journey(subway_ui.distance>>1);
            sw_encounter room=sw_encounter_at(sw_room_visit(route,subway_ui.lap));
            assert(subway_graph.paints==prior+1 && !sw_geometry.dropped && !sw_lighting.overflow);
            prior=subway_graph.paints;
            char name[64];
            snprintf(name,sizeof name,"%s-cadence-%04u",large?"large":"normal",frames++);
            write_ppm(out,"SUBWAY",name);
            fprintf(timing,"SUBWAY_%s.ppm,%u,%.7f,%.7f,%u,%u,%u,%u,%u,%d,%d,%d,%u\n",name,ms,
                    phase/(double)SW_BAR,subway_ui.distance/(2.*SW_BAR),graph_h(),
                    prior,seed,subway_ui.lap,room.visit,route.x,room.venue,room.raven,subway_ui.rate);
        }
        assert(!fclose(timing));
    }
}

#ifdef BGIRL_SUBWAY_SPATIAL_TEST
/* Check admitted, projected motif strokes, not just the anchor descriptor.
 * Use two neighboring fully visible frames against the actual room draw. */
static int check_venue_mount(void)
{
    subway_seed = 0x106;
    sw_encounter room = sw_encounter_at(1);
    for (int h=102; h<=220; h+=118) {
        sw_route route=sw_journey(4*SW_BAR);
        route.x=128;
        sw_geometry.camera=(ca_fm1_camera){64,256,SW_WIDTH,h,0,0,128,128};
        sw_geometry.count=sw_geometry.attempted=sw_geometry.clipped=sw_geometry.dropped=0;
        memset(&sw_lighting,0,sizeof sw_lighting);
        observations=0;
        observe_geometry=1;
        sw_warehouse(route,0,SW_WIDTH,room);
        observe_geometry=0;
        const int bases[]={-8,120};
        unsigned neighbors=0, failed=0;
        for (unsigned i=0; i<NELEM(bases); i++) {
            observed_rect face=witness(0,SW_OBS_FACE,bases[i]);
            observed_rect frame=witness(0,SW_OBS_FRAME,bases[i]);
            assert(frame.x>=face.x && frame.xx<=face.xx && frame.y>=face.y && frame.yy<=face.yy);
            assert(frame.x>=0 && frame.xx<SW_WIDTH);
            unsigned paper=frame.stroke;
            assert(paper<sw_geometry.count);
            sw_stroke rect=sw_geometry.stroke[paper];
            assert(rect.x0==frame.x && rect.x1==frame.xx && rect.y0==frame.y && rect.y1==frame.yy);
            assert(rect.ink==(SW_SHADOW|SW_FILL) || rect.ink==(SW_ROOM_PAPER|SW_FILL));
            int outside=0;
            const cfa_mount_slot *slots[]={&sw_slot_venue_flyer_0,&sw_slot_venue_flyer_1,&sw_slot_venue_flyer_2};
            uint32_t flyer=sw_venue_hash(room.visit,(int)i,41);
            int raven=(int)i==room.raven;
            unsigned variant=raven ? 1 : room.venue==SW_CHROME ? 0 : room.venue==SW_ACID ?
                             (flyer&3)==0 : flyer&1;
            unsigned marks=slots[raven ? SW_CHROME : room.venue]->variants[variant]->count;
            assert(marks && paper+marks<sw_geometry.count);
            for (unsigned j=paper+1; j<=paper+marks; j++) {
                sw_stroke st=sw_geometry.stroke[j];
                assert(st.ink==SW_ROOM_TRIM || st.ink==SW_LIGHT);
                outside |= st.x0<frame.x || st.x1<frame.x || st.x0>frame.xx || st.x1>frame.xx ||
                           st.y0<rect.y0 || st.y0>rect.y1 || st.y1<rect.y0 || st.y1>rect.y1;
            }
            failed+=outside;
            neighbors+=!outside;
        }
        assert(neighbors);
        if (failed) {
            fprintf(stderr,"Warehouse flyer mount raster failure height=%d: %u intact neighbor(s)\n",h,neighbors);
            return 1;
        }
    }
    puts("Warehouse flyer mount raster PASS NORMAL/LARGE");
    return 0;
}
#endif

static void check_venues(void)
{
    unsigned high=0, attempted=0, clipped=0, rare=0;
    for (subway_seed=0x100; subway_seed<0x120; subway_seed++) {
        int last=-1;
        for (uint32_t visit=0; visit<6; visit++) {
            sw_encounter room=sw_encounter_at(visit);
            assert(room.venue!=last);
            last=room.venue;
            rare+=room.raven>=0;
            assert(room.raven==-2 || (room.raven>=0 && room.raven<4));
            for (int h=102; h<=220; h+=118)
            for (unsigned part=0; part<2; part++) {
                uint32_t p=part ? 46*SW_BAR : 0;
                uint32_t end=part ? SW_LOOP : 18*SW_BAR;
                for (;p<end;p+=SW_BAR/32) {
                    subway_graph.word=SUB_RUNNING|p|((p&SW_BAR)?SUB_DROP:0);
                    sw_scene(p,h,sw_journey(p),room);
                    assert(!sw_geometry.dropped && !sw_lighting.overflow);
                    if (sw_geometry.count>high) high=sw_geometry.count;
                    if (sw_geometry.attempted>attempted) attempted=sw_geometry.attempted;
                    if (sw_geometry.clipped>clipped) clipped=sw_geometry.clipped;
                }
            }
        }
        assert(sw_encounter_at(UINT32_MAX).venue!=sw_encounter_at(0).venue);
        assert(sw_encounter_at(UINT32_MAX).venue!=sw_encounter_at(UINT32_MAX-1).venue);
    }
    assert(rare);
    /* An attachment is visible on the native floor scanline even where
     * the upper modules are clipped. Isolate the stack from floor trim. */
    sw_geometry.camera=(ca_fm1_camera){64,256,SW_WIDTH,220,0,0,128,128};
    sw_geometry.hidden_left=sw_geometry.hidden_right=0;
    sw_domain(0,SW_WIDTH);
    sw_geometry.count=0;
    const uint8_t ink[]={0,SW_ROOM_TRIM};
    sw_sound_system(120,SW_ACID,0,ink);
    assert(sw_geometry.count && sw_geometry.stroke[0].y1==sw_screen_y(SW_EMITTER_Y));
    sw_geometry.count=0;
    const cfa_mount_slot *slot=&sw_slot_venue_flyer_0;
    sw_cast cast={0,0,SW_LIGHT};
    ca_fm1_mount_pose wall={20,0,1};
    ca_fm1_rect face={0,22,127,67};
    sw_draw_poster(wall,face,50,34,slot,cast,SW_SHADOW);
    assert(sw_geometry.count==slot->variants[0]->count+1);
    sw_geometry.count=0;
    face.right=74; /* Intersects the frame but cannot support its badge. */
    sw_draw_poster(wall,face,50,34,slot,cast,SW_SHADOW);
    assert(sw_geometry.count==1);
    sw_geometry.count=0;
    face.right=127;
    cast.variant=slot->count; /* No recipe exists for this variant. */
    sw_draw_poster(wall,face,50,34,slot,cast,SW_SHADOW);
    assert(sw_geometry.count==1);
    assert(sw_room_visit(sw_journey(SW_LOOP-1),0)==sw_room_visit(sw_journey(0),1));
    printf("Venue sweep: attempts=%u accepted=%u clipped=%u dropped=0 wash overflow=0 rare=%u\n",
           attempted,high,clipped,rare);
}

int main(int argc, char **argv)
{
    if (check_route()) return 1;
#ifdef BGIRL_SUBWAY_SPATIAL_TEST
    if (getenv("BGIRL_NATIVE_VENUE_MOUNT")) return check_venue_mount();
    check_attachments(220);
    check_attachments(102);
#endif
    assert(argc == 2);
    if (getenv("BGIRL_NATIVE_VENUE_ORACLE")) {
        check_venues();
        return 0;
    }
    const char *cadence=getenv("BGIRL_NATIVE_WAREHOUSE_CADENCE");
    if (cadence) {
        capture_warehouse(argv[1],strtoul(cadence,NULL,0));
        return 0;
    }
#ifdef BGIRL_SUBWAY_SPATIAL_TEST
    if (getenv("BGIRL_NATIVE_MASK_ORACLE")) {
        for (int large=0; large<2; large++) {
            stage_setup(0); pal(UI_STUDIO_INDEX);
            ui_home_view=HV_SUBWAY;
            ui_prefs=large ? PREF_LARGE : 0;
            song.playing=1;
            check_relocated_grade();
            check_landmark_masks();
            if (check_cutaway()) return 1;
        }
        return 0;
    }
    const char *door_only=getenv("BGIRL_NATIVE_DOOR_ORACLE");
    if (door_only) {
        int failed=0;
        for (int large=0; large<2; large++) {
            stage_setup(0); pal(UI_STUDIO_INDEX);
            ui_home_view=HV_SUBWAY;
            ui_prefs=large ? PREF_LARGE : 0;
            song.playing=1;
            failed|=check_door_rasters(argv[1],large,door_only);
        }
        return failed;
    }
#endif
    const uint32_t phases[] = {0,18*65536+32768,19*65536+32768,20*65536,21*65536,
        21*65536+16384,23*65536,28*65536+32768,29*65536+32768,30*65536,31*65536,32*65536,33*65536,
        34*65536+32768,35*65536+32768,36*65536,44*65536+32768,
        45*65536+32768,46*65536,47*65536};
    const char *names[] = {"street","down-entry","down-exit","platform","train-a",
        "train-b","train-c","up-entry","up-exit","waterfront","waterfront-a",
        "waterfront-b","waterfront-c","water-down-entry","water-down-exit",
        "platform-return","street-up-entry","street-up-exit","street-return","loop-seam"};
    unsigned max_attempts = 0, max_emitted = 0;
    const char *capture = getenv("BGIRL_NATIVE_SUBWAY_SEQUENCE");
    unsigned capture_seed = capture ? (unsigned)strtoul(capture,NULL,0) : 0x106;
    if (!capture_seed) capture_seed = 0x106;
    int sparse = getenv("BGIRL_NATIVE_SUBWAY_SPARSE") != NULL;
#ifndef BGIRL_PARENT_SUBWAY
    unsigned max_cells = 0, max_submissions = 0, max_clipped = 0;
    uint32_t peak_seed = 0, peak_phase = 0;
    int peak_large = 0;
    assert(sw_first(-1,64).cell == -1 && sw_first(-1,64).x == -63);
    assert(sw_first(63,64).cell == 0 && sw_first(64,64).cell == 1);
    assert(sw_eye(sw_journey((20u<<16)-1)) == SW_RISE-1);
    assert(sw_eye(sw_journey(20u<<16)) == SW_RISE);
    assert(sw_eye(sw_journey((30u<<16)-1)) == 0);
    assert(sw_eye(sw_journey(30u<<16)) == 0);
    subway_seed = 0x106;
    assert(sw_train_x(5u<<16)-sw_train_x((5u<<16)+16384) > 16);
    uint32_t detail = sw_detail(SW_STREET,0,4,0);
    subway_seed = 0x107;
    assert((detail & 3) != (sw_detail(SW_STREET,0,4,0) & 3));
#endif
    for (int large = 0; large < 2; large++) {
#if !defined(BGIRL_PARENT_VIEWPORT) && !defined(BGIRL_PARENT_SUBWAY)
        check_light_pixels(large);
        check_panel(argv[1],large);
        subway_ui.rate = 1;
#endif
        const uint8_t other_views[] = {HV_SCOPE,HV_TRACKS,HV_LEVELS,HV_CREW,HV_BLOCK_PARTY};
        for (unsigned i = 0; i < NELEM(other_views); i++) {
            stage_setup(0); pal(UI_STUDIO_INDEX);
            ui_home_view = other_views[i];
            ui_prefs = large ? PREF_LARGE : 0;
            draw(S_ENV);
            printf("Untouched HOME %u large=%d hash=%08x\n",other_views[i],large,
                   fnv(2166136261u,host_screen,sizeof host_screen));
        }
        stage_setup(0); pal(UI_STUDIO_INDEX);
        ui_home_view = HV_SUBWAY;
        ui_prefs = large ? PREF_LARGE : 0;
        song.playing = 1;
#ifndef BGIRL_PARENT_SUBWAY
        assert(sw_slot_street.mount == sw_slot_platform.mount);
        assert(sw_slot_street.variants == sw_slot_platform.variants);
        (void)subway_frame(0,0x10a);
        assert(sw_posters.street.variant == sw_posters.platform.variant);
        assert(sw_posters.street.variant == 0);
        const sw_cast street = sw_posters.street, platform = sw_posters.platform;
        (void)subway_frame(20*SW_BAR,0x10a);
        assert(!memcmp(&sw_posters.street,&street,sizeof street));
        assert(!memcmp(&sw_posters.platform,&platform,sizeof platform));
        (void)subway_frame(30*SW_BAR,0x106);
        assert(sw_posters.street.variant == 2 && sw_posters.platform.variant == 1);
        (void)subway_frame(30*SW_BAR,0x107);
        assert(sw_posters.street.variant == 1 && sw_posters.platform.variant == 2);
        printf("Poster casts large=%d 0x106=record/crown 0x107=crown/record 0x10a=bolt/bolt\n",large);
#endif
        uint32_t hashes[NELEM(phases)];
        for (unsigned i = 0; i < NELEM(phases); i++) {
            hashes[i] = subway_frame(phases[i],capture_seed);
            char name[64];
            snprintf(name,sizeof name,"%s-%02u-%s",large?"large":"normal",i,names[i]);
            write_ppm(argv[1],"SUBWAY",name);
            if (i) assert(hashes[i] != hashes[i-1]);
            printf("%s phase=%u hash=%08x\n",name,phases[i],hashes[i]);
        }
        printf("capture: %s y=%u height=%u seed=%u step=8192 Q16 bars\n",
               large?"large":"normal",graph_y(),graph_h(),capture_seed);
        uint32_t readouts = readout_hash();
        for (unsigned seed = 1; seed < 6; seed++) {
            for (int i = NELEM(phases)-1; i >= 0; i--) {
                uint32_t other = subway_frame(phases[i],seed);
                assert(other != hashes[i]);
                assert(readout_hash() == readouts);
                fm1_ms += (i % 2 ? 142u : 23u);
                assert(subway_frame(phases[i],capture_seed) == hashes[i]);
            }
        }
        for (unsigned i = 0; i < SW_LOOP/2048; i++) {
            uint32_t dense = subway_frame(i*2048,capture_seed);
            for (unsigned check = 0; check < NELEM(phases); check++)
                if (phases[check] == i*2048) assert(dense == hashes[check]);
            if (sw_geometry.attempted > max_attempts) max_attempts = sw_geometry.attempted;
            if (sw_geometry.count > max_emitted) {
                max_emitted = sw_geometry.count;
#ifndef BGIRL_PARENT_SUBWAY
                peak_seed = capture_seed;
                peak_phase = i*2048;
                peak_large = large;
#endif
            }
#ifndef BGIRL_PARENT_SUBWAY
            if (sw_geometry.submissions > max_submissions) max_submissions = sw_geometry.submissions;
#endif
            if (capture && !sparse && !(i & 3)) {
                char name[64];
                snprintf(name,sizeof name,"%s-series-%03u",large?"large":"normal",i/4);
                write_ppm(argv[1],"SUBWAY",name);
            }
        }
#ifndef BGIRL_PARENT_SUBWAY
        /* Exact review reproducer through publish and the real HOME draw. */
        (void)subway_frame(182598,361798);
        printf("Review case seed=361798 phase=182598 height=%u emitted=%u clipped=%u dropped=%u\n",
               graph_h(),sw_geometry.count,sw_geometry.clipped,sw_geometry.dropped);
        /* Cover both transitions and their boundaries at finer steps with
         * widely spaced seeds, including the failing seed. */
        unsigned transition_peak = 0;
        const uint32_t entrances[] = {0, 15u<<16, 18u<<16, 28u<<16, 34u<<16, 44u<<16};
        for (uint32_t i = 0; i < 4096; i++) {
            subway_seed = 361798u + i*0x9e3779b9u;
            for (unsigned stair = 0; stair < NELEM(entrances); stair++) {
                for (uint32_t offset = 0; offset <= (2u<<16); offset += 512) {
                    check_geometry(entrances[stair] + offset);
                    if (sw_geometry.count > transition_peak) transition_peak = sw_geometry.count;
                    if (sw_geometry.count > max_emitted) {
                        max_emitted = sw_geometry.count;
                        peak_seed = subway_seed;
                        peak_phase = entrances[stair] + offset;
                        peak_large = large;
                    }
                }
            }
        }
        printf("Transition sweep height=%u emitted=%u dropped=0\n",graph_h(),transition_peak);
        for (unsigned seed = 0; seed < 1024; seed++) {
            subway_seed = seed;
            for (uint32_t phase = 0; phase < SW_LOOP; phase += 1024) {
                check_geometry(phase);
                if (sw_geometry.count > max_emitted) {
                    max_emitted = sw_geometry.count;
                    peak_seed = subway_seed;
                    peak_phase = phase;
                    peak_large = large;
                }
                if (sw_geometry.attempted > max_attempts) max_attempts = sw_geometry.attempted;
                if (sw_geometry.clipped > max_clipped) max_clipped = sw_geometry.clipped;
                if (sw_geometry.cells > max_cells) max_cells = sw_geometry.cells;
            }
        }
#endif
        song.playing = 0;
        (void)subway_frame(phases[7],0x106u);
        uint32_t frozen = subway_graph.paints, frozen_hash = graph_hash();
        for (unsigned i = 0; i < 16; i++) { fm1_ms += 71; ui_draw(); }
        assert(subway_graph.paints == frozen && graph_hash() == frozen_hash);
#ifdef BGIRL_SUBWAY_SPATIAL_TEST
        check_relocated_grade();
        if (check_door_rasters(NULL,large,NULL)) return 1;
        check_landmark_masks();
        if (check_cutaway()) return 1;
        check_rendered_contacts();
        check_rendered_upper_joints();
#endif
        check_section_accent(argv[1],large);
    }
#ifndef BGIRL_PARENT_SUBWAY
    printf("Geometry maxima: cells=%u clipped=%u band submissions (capture seed)=%u dropped=0\n",
           max_cells,max_clipped,max_submissions);
    printf("Peak seed=%u phase=%u large=%d\n",peak_seed,peak_phase,peak_large);
#endif
    printf("Light peak contributors=%u visited=%u blended=%u rows=%u band-visits=%u scratch=%zu\n",
           peak_lights,peak_visited,peak_blended,peak_rows,peak_band_visits,sizeof sw_lighting);
    printf("Native RGB565 PASS requested=%u storage-cap=%u emitted=%u geometry=%zu state=%zu\n",
           max_attempts,SW_CAP,max_emitted,sizeof sw_geometry,sizeof subway_graph);
}
