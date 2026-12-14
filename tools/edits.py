# Character offsets in the pinned source, with LF line endings.
# Work backwards so the insertions don't move later offsets.
changes = {
    'src/t2k_runtime/app/vlm_layer.h': [
        (842, 842, '#include "vlm_catalog.h"\n'),
        (1573, 2184, """\
using vlm_catalog::Effect;
using vlm_catalog::effects;
using vlm_catalog::effect_name;
using vlm_catalog::"""),
        (2201, 4939, ';\n'),
    ],
    'src/t2k_runtime/game/feedback_renderer.cpp': [
        (0, 0, '#include "beam.h"\n'),
        (3028, 3028, '        const unsigned y=from_top?line:height-1-line;\n'),
        (3064, 3099, """\
y*768;
        auto* page=t25::target(framebuffer);
        if(page){
            // The Jaguar addresses the ground by inverse distance to the
            // horizon. Both neighbours share the exact same boundary depth.
            auto depth=[&](unsigned i){return float(distance)/512.f/std::max(1u,128-i);};
            page->strip(y,depth(line+!from_top),depth(line+from_top));
        }
"""),
        (3382, 3382, '            if(page)page->paint(x,y,uint16_t((colour&0xff00)|luminance));\n'),
        (9417, 9417, """\
 // A full-page feedback pass replaces the previous geometry even when
 // no clear blit was issued. Reuse its colour on a single distant surface.
 t25::Page* background=nullptr;
 if(t25::sink && width==384 && !dx && !dy && dst.bytes==2 && dst.width==384){
    t25::sink->clear(fb);
    background=t25::target(fb);
    if(background)for(unsigned row=0;row<height;row++)background->strip(row,2048,2048);
 }
"""),
        (10086, 10086, '    if(background)background->paint(column,row,m.read_word(dest));\n'),
    ],
    'src/t2k_runtime/game/gpu_framebuffer.cpp': [
        (0, 0, '#include "beam.h"\n'),
        (850, 850, '    if(t25::sink)t25::sink->clear(screen);\n'),
    ],
    'src/t2k_runtime/game/object_scanout.cpp': [
        (0, 0, '#include "beam.h"\n'),
        (1657, 1661, ',int row=-1) {\n'),
        (3187, 3187, """\
    auto* spatial=t25::sink && row>=0 && bits==16 && pitch==1 && stride==96 && !reflected && !modified?
        t25::sink->scan(data,row,x-int(start_pixel)):nullptr;
"""),
        (6615, 6615, """\
            if(spatial && colour){
                const unsigned position=(source-0x100000)/2%(384*280);
                if(spatial->ink[position]==colour){
                    if(!transparent)line[dest_x]=0;
                    continue;
                }
            }
"""),
        (13422, 13422, """\
    // Keep the hardware background behind the overlays when it expands
    // beyond the display. The cartridge's bitmaps are untouched.
    if(t25::sink)t25::sink->begin(background);
"""),
        (13670, 13670, '\n                '),
        (14492, 14492, 't25::sink?0:'),
        (14635, 14638, ',int(row));\n'),
    ],
    'src/t2k_runtime/game/particle_renderer.cpp': [
        (0, 0, '#include "beam.h"\n'),
        (1267, 1270, ',float depth,t25::Shape kind=t25::Shape::Particle,float lift=0){\n'),
        (1437, 1437, ' if(t25::sink)t25::stamp(fb,uint32_t(x),uint32_t(y),depth,colour,weight,kind,lift);\n'),
        (2679, 2679, """\
 // The three explosion rings have 16, 14 and 12 intervals. Each
 // successive ring doubles its radius and sits 16 divisor units nearer.
 const bool power=t25::sink && m.draw_role==DrawRole::power_up;
 const bool burst=power && kind!=1 && (count==16 || count==14 || count==12);
 const unsigned band=burst?(16-count)/2:0;
 const float age=std::min(1.f,float(raw_radius>>band)/(50*65536.f));
"""),
        (2697, 2697, """\
 if(burst && !band && raw_radius==2*65536 && divisor && t25::target(fb))
  t25::sink->pending[t25::Pages::index(fb)].push_back({{float(int32_t(cx)),float(int32_t(cy)),float(divisor),uint16_t(colour)},
                               t25::Pages::index(fb),float(phase&255)*.024543693f});
"""),
        (3259, 3259, """\
   float lift=0;
   if(burst){
    // Tilt the three expanding circles on different axes. The web is
    // still the source of the explosion, even on a deep lane.
    float axis=int32_t(sine(m,phase+band*85))/128.f;
    lift=age*(2-age)*(.32f+(.42f+.18f*band)*axis);
   }else if(power && (count==20 || count==24 || (count==12 && kind==1))){
    float angle=float(phase&255)*.024543693f;
    float radius=int32_t(raw_radius)/65536.f;
    lift=(.16f+.25f*std::min(1.f,std::abs(radius)/90.f))*std::sin(angle+.042f*radius-.009f*divisor);
   }
"""),
        (3307, 3310, ',divisor,t25::Shape::Particle,lift);\n'),
        (4370, 4370, """\
     float lift=0;
     if(t25::sink && (m.draw_role==DrawRole::enemy || m.draw_role==DrawRole::particle) && p[3]){
      float towards=int32_t(p[2]-z)/(16384.f*p[3]);
      lift=std::min(1.f,p[3]/240.f)*(.23f+.75f*towards);
     }
"""),
        (4522, 4525, ',divisor,t25::Shape::Particle,lift);\n'),
        (5970, 5973, ',depth);\n'),
        (6660, 6660, """\
 auto* page=t25::target(fb);
 if(page && streaks==3 && t25::webFlight(m.read_long(0xe326)))page->spacing=int32_t(separation)/16384.f;
"""),
        (7032, 7032, """\
   // Save the unprojected star before the 384-column clip. One record
   // per star. The cartridge still draws and times every streak sample.
   if(page && !streak)
    page->stars.push_back({int32_t(sx)/16384.f,-float(int32_t(sy))/16384.f,z/16384.f,colour});
"""),
        (7527, 7569, '     point(m,fb,x,y,colour,1,divisor,t25::Shape::Star);\n'),
        (8855, 8891, 'point(m,fb,x,y,color,1,2048,t25::Shape::Star);\n'),
        (11342, 11342, ',depth'),
        (13055, 13058, ',divisor);\n'),
    ],
    'src/t2k_runtime/game/polygon_renderer.cpp': [
        (0, 0, '#include "beam.h"\n'),
        (5885, 5889, ',t25::Page* page) {\n'),
        (6716, 6716, '        if(page)page->mark(x,row,uint16_t((colour&255)<<8)|uint16_t(shade));\n'),
        (7033, 7037, ',t25::Page* page=nullptr) {\n'),
        (8652, 8652, ',page'),
        (9458, 9458, ',page'),
        (13875, 13875, """\
    // The normal claw projectile shares the expanding pixel program.
    // Keep its complete sprite together, including the second player's.
    const bool bolt=source==0x820000 && (start_source==0xb6000a || start_source==0xb60000);
    const float spread=t25::sink && particle_pixels && !award && !shot && !bolt &&
        memory.draw_role==DrawRole::particle?std::min(1.f,memory.read_long(input+12)/786432.f):0;
"""),
        (17651, 17651, """\
{
                    if(!screen_space && t25::sink){
                        // A texel keeps its trajectory through trimming and rescaling.
                        uint32_t seed=(source_y*320+source_x)*2654435769u;
                        float lift=spread*(float(seed>>16)/65536*1.34f-.46f);
                        t25::stamp(framebuffer,px,py,depth,colour,1,
                            particle_pixels && !shot && !bolt?t25::Shape::Particle:t25::Shape::Sprite,lift);
                    }
                   """),
        (17715, 17715, '                }\n'),
        (19219, 19219, """\
    if(t25::sink && claw && claw==memory.read_long(0xcb08) && depth)
        if(auto page=t25::target(framebuffer))
            page->rim.claw={int32_t(tx)/(128.f*depth)+memory.read_long(0xf03efc),
                            int32_t(ty)/(128.f*depth)+memory.read_long(0xf03ef8),float(depth),0};
"""),
        (22627, 22627, """\
        auto* page=t25::target(framebuffer);
        if(page && !page->triangle(t25::Shape::Model,triangle[0],triangle[1],triangle[2],depth,depth,depth,colour))page=nullptr;
"""),
        (22736, 22739, ',page);\n'),
        (26674, 26674, """\
        auto* page=t25::target(framebuffer);
        bool first=page && page->triangle(t25::Shape::Lane,a,b,c,near_depth,near_depth,far_depth,colour);
"""),
        (26748, 26748, ',first?page:nullptr);\n        bool second=page && page->triangle(t25::Shape::Lane,d,c,b,far_depth,far_depth,near_depth,colour'),
        (26825, 26828, ',second?page:nullptr);\n'),
    ],
    'src/t2k_runtime/game/vector_transform.cpp': [
        (0, 0, '#include "beam.h"\n'),
        (12983, 12987, ',t25::Page* page=nullptr) {\n'),
        (13833, 13833, '            if(page)page->mark(px,py,uint16_t((color&255)<<8)|shade);\n'),
        (16013, 16013, """\
    auto* flight=t25::sink && memory.draw_role==DrawRole::web && t25::webFlight(memory.read_long(0xe326))?
        t25::target(framebuffer):nullptr;
"""),
        (16613, 16613, """\
        // Odd and even vertices form the two ends of one lane divider.
        // Keep both from this picture before colour suppression and clipping.
        auto record=[&](unsigned id,const auto& v){
            if(!t25::sink || memory.draw_role!=DrawRole::web || id<1 || id>44 || int32_t(v.z)<=0)return;
            if(auto page=t25::target(framebuffer)){
                auto& points=(id&1)?page->rim.nodes:page->rim.back;
                points[(id-1)/2]={float(int32_t(v.screen_x)),float(int32_t(v.screen_y)),float(v.z),0};
            }
        };
        record(index,fixed);
"""),
        (17133, 17133, '            record(next,moving);\n'),
        (17240, 17240, """\
            if(flight){
                // Keep homogeneous screen coordinates even behind the camera.
                // The clipped line below still owns its normal raster writes.
                auto raw=[&](const auto& v){
                    unsigned intensity=int32_t(v.z)>0?v.intensity>>16:memory.read_long(0xf03fdc)>>8;
                    return t25::Point{int32_t(v.x)/128.f,int32_t(v.y)/128.f,float(int32_t(v.z)),
                                      uint16_t((color<<8)|(intensity&255))};
                };
                const float copies=(memory.read_long(0xf03fd0)&2)?1.f:2.f;
                flight->draws.push_back({t25::Shape::Web,raw(moving),raw(fixed),{},copies});
            }
"""),
        (18014, 18014, '            const auto a=first,b=second;\n'),
        (18060, 18060, """\
{
                const unsigned copies=(memory.read_long(0xf03fd0)&2)?1:2;
                auto* page=t25::target(framebuffer);
                if(page && !flight && !page->beam(first,second,a,b,int32_t(moving.z),int32_t(fixed.z),color,copies))page=nullptr;
                """),
        (18117, 18230, """\
copies,enhanced,page);
            }
"""),
        (21230, 21230, """\
{
                auto* page=t25::target(framebuffer);
                if(page && !page->beam(start,end,start,end,(position[2]-step[2])>>14,position[2]>>14,color,1))page=nullptr;
               """),
        (21281, 21284, """\
,false,page);
            }
"""),
    ],
}


def adapt(name, data):
    text = data.decode("utf-8-sig").replace("\r\n", "\n")
    for start, end, replacement in reversed(changes[name]):
        text = text[:start] + replacement + text[end:]
    return text
