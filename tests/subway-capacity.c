/* SPDX-License-Identifier: GPL-3.0-only */
/* Build with subway-capacity.py, which supplies counters and forced inputs
 * to the preprocessed native renderer. No firmware hooks are required. */
#include "subway-render.c"

static unsigned max_u(unsigned a, unsigned b) { return a>b ? a : b; }

static void capacity_paint(uint32_t phase, int h, sw_route route, int venue)
{
    memset(accepted,0,sizeof accepted);
    memset(wash,0,sizeof wash);
    group=FIXED;
    sw_posters.ready=0;
    sw_scene(phase,h,route,(sw_encounter){0,venue,-2});
    unsigned sum=0;
    for (unsigned i=0; i<GROUPS; i++) sum+=accepted[i];
    assert(group==FIXED && sum==sw_geometry.count && !sw_geometry.dropped);
    assert(sw_geometry.attempted==sum+sw_geometry.clipped);
}

static void check_flyer_y(void)
{
    const cfa_mount_slot *slots[] = {
        &sw_slot_venue_flyer_0, &sw_slot_venue_flyer_1, &sw_slot_venue_flyer_2
    };
    for (unsigned i=0; i<NELEM(slots); i++) {
        const cfa_mount_slot *slot=slots[i];
        assert(34+slot->mount->frame[1]>=sw_face_venue_flyer_0.top);
        assert(41+slot->mount->frame[3]<=sw_face_venue_flyer_0.bottom);
        for (unsigned v=0; v<slot->count; v++)
        for (unsigned k=0; k<slot->variants[v]->count; k++) {
            const uint8_t *s=slot->variants[v]->segments[k];
            assert(34+s[3]>=0 && 41+s[3]<100 && 34+s[5]>=0 && 41+s[5]<100);
        }
    }
}

int main(void)
{
    check_flyer_y();
    /* Enumerate the entire Q16 route, then collapse identical visible-portal
     * poses. A visible portal forces eye=0; phase affects only the lower
     * platform's train, and the instrumented runner rejects that builder. */
    uint32_t poses[SW_ROUTE_WORLD]={0};
    unsigned nposes=0;
    for (uint32_t p=0; p<SW_LOOP; p++) {
        sw_route r=sw_journey(p);
        sw_portal porthole=sw_warehouse_portal(r);
        if (!porthole.visible) {
            /* Neither full-room shortcut can run below this depth. */
            assert(porthole.depth<22);
            continue;
        }
        assert(!r.eye && r.x>=0 && r.x<SW_ROUTE_WORLD);
        if (!poses[r.x]) { poses[r.x]=p+1; nposes++; }
    }
    unsigned attempted=0, clipped=0, overlap=0, full=0;
    for (int h=102; h<=220; h+=118) {
        unsigned peak=0, peak_wash[SW_LIGHT_LAYERS]={0};
        int peak_x=-1, peak_venue=-1, peak_raven=-2;
        for (int x=0; x<SW_ROUTE_WORLD; x++) {
            if (!poses[x]) continue;
            uint32_t phase=poses[x]-1;
            sw_route r=sw_journey(phase);
            unsigned exterior=0, fixed_wash[SW_LIGHT_LAYERS]={0};
            unsigned lamps[4]={0}, lamp_wash[4]={0};
            /* Street sky/store roof randomization only moves on-screen Y
             * at eye=0, hence cannot affect clipping. Exhaust global poster
             * choices and independently maximize each periodic lamp group. */
            cast_bits=flyer_bits=rare_all=0;
            for (poster_bay=0; poster_bay<4; poster_bay++)
            for (poster_variant=0; poster_variant<sw_slot_street.count; poster_variant++)
            for (lamp_bits=0; lamp_bits<32; lamp_bits++) {
                capacity_paint(phase,h,r,SW_ACID);
                exterior=max_u(exterior,accepted[FIXED]);
                for (unsigned l=0; l<4; l++) {
                    lamps[l]=max_u(lamps[l],accepted[LAMP+l]);
                    lamp_wash[l]=max_u(lamp_wash[l],wash[1][LAMP+l]);
                }
                for (unsigned l=0; l<SW_LIGHT_LAYERS; l++)
                    fixed_wash[l]=max_u(fixed_wash[l],wash[l][FIXED]);
            }
            for (unsigned l=0; l<4; l++) {
                exterior+=lamps[l];
                fixed_wash[1]+=lamp_wash[l];
            }
            for (unsigned l=0; l<SW_LIGHT_LAYERS; l++) {
                peak_wash[l]=max_u(peak_wash[l],fixed_wash[l]);
                if (fixed_wash[l]>SW_LIGHTS_PER_LEVEL) {
                    fprintf(stderr,"Warehouse wash bound failed h=%d x=%d layer=%u requested=%u cap=%u\n",
                            h,x,l,fixed_wash[l],SW_LIGHTS_PER_LEVEL);
                    return 1;
                }
            }
            if (fixed_wash[1] && fixed_wash[2]) overlap++;
            /* Beat and DROP affect appearance, not admission. Witness all
             * four combinations at each pose; ray sweep is bounded above
             * by the directed extreme in the instrumented renderer. */
            subway_graph.word=0;
            capacity_paint(phase,h,r,SW_DUB);
            unsigned ref_accepted[GROUPS], ref_wash[SW_LIGHT_LAYERS][GROUPS];
            memcpy(ref_accepted,accepted,sizeof accepted);
            memcpy(ref_wash,wash,sizeof wash);
            for (unsigned flags=1; flags<4; flags++) {
                subway_graph.word=(flags&1 ? 2700 : 0) | (flags&2 ? SUB_DROP : 0);
                capacity_paint(phase,h,r,SW_DUB);
                assert(!memcmp(ref_accepted,accepted,sizeof accepted));
                assert(!memcmp(ref_wash,wash,sizeof wash));
            }
            subway_graph.word=0;
            if (sw_warehouse_portal(r).depth>=32) full++;
            poster_bay=poster_variant=lamp_bits=0;
            for (int venue=0; venue<SW_VENUES; venue++) {
                unsigned best[2][7]={{0}};
                for (rare_all=0; rare_all<2; rare_all++)
                /* Only these bits enter stack/deck positions. Upper and
                 * lower bits vary independently; unused bit 3 on one side
                 * merely repeats some choices. Flyer X jitter and variant
                 * are separate; Y jitter stays within the mount and LCD. */
                for (unsigned low=0; low<32; low++)
                for (unsigned high=0; high<8; high++)
                for (unsigned flyer=0; flyer<8; flyer++) {
                    cast_bits=low+(high<<8);
                    flyer_bits=((flyer&3)<<4)+((flyer&4)?1:0);
                    capacity_paint(phase,h,r,venue);
                    attempted=max_u(attempted,sw_geometry.attempted);
                    clipped=max_u(clipped,sw_geometry.clipped);
                    for (unsigned b=0; b<7; b++)
                        best[rare_all][b]=max_u(best[rare_all][b],
                                               accepted[GEAR+b]+accepted[FLYER+b]);
                }
                /* At most one raven, in bay 0..3. Maximize the whole legal
                 * joint load, allowing more independent hash outcomes than
                 * any concrete seed may realize. */
                for (int raven=-1; raven<4; raven++) {
                    unsigned bound=exterior;
                    for (int b=-1; b<=5; b++)
                        bound+=best[raven>=0 && raven==b][b+1];
                    if (bound>peak) {
                        peak=bound; peak_x=x; peak_venue=venue; peak_raven=raven;
                    }
                    if (bound>SW_CAP) {
                        fprintf(stderr,"Warehouse stroke bound failed h=%d x=%d venue=%d raven=%d accepted<=%u cap=%u\n",
                                h,x,venue,raven,bound,SW_CAP);
                        return 1;
                    }
                }
                rare_all=0;
            }
        }
        printf("Warehouse capacity h=%d poses=%u accepted<=%u/%u peak x=%d venue=%d raven=%d "
               "wash<=%u,%u,%u/%u dropped=0 overflow=0\n",
               h,nposes,peak,SW_CAP,peak_x,peak_venue,peak_raven,
               peak_wash[0],peak_wash[1],peak_wash[2],SW_LIGHTS_PER_LEVEL);
        assert(peak>0 && peak_wash[1]>0 && peak_wash[2]>0);
    }
    assert(overlap && full);
    printf("Forced measurement maxima: attempted=%u clipped=%u (not joint bounds); "
           "coexisting street/room wash poses=%u full-depth poses=%u\n",
           attempted,clipped,overlap,full);
}
