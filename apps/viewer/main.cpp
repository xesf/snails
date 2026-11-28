// snails-viewer: phase 2 test bed. Draws real content from the packs through SpriteBatch
// (theme background layers, animated snails, sprite-font text), plays music and sounds, and reads
// keyboard, mouse and gamepad input.
//
//   snails-viewer                 window, Metal renderer
//   snails-viewer --soft          window, software renderer (shown through Metal)
//   snails-viewer --compare DIR   render one frame with both renderers, write PNGs and a diff to DIR,
//                                 exit 1 if they differ by more than filtering rounding
// Keys: 1-4 theme, M music on/off, F full screen, Esc quit. Click (or gamepad A) plays a sound.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "audio/mixer.h"
#include "codec/codec.h"
#include "content/library.h"
#include "core/file.h"
#include "core/log.h"
#include "data/record_io.h"
#include "gfx/effects.h"
#include "gfx/soft_device.h"
#include "gfx/sprite_batch.h"
#include "gfx/sprite_font.h"
#include "resources/resource_manager.h"
#include "platform.h"

using namespace brain;

namespace {

constexpr u32 VIRTUAL_W = 1280, VIRTUAL_H = 720;  // NativeScreenWidth/Height of the original

struct SpriteAnim {
  TextureId texture = 0;
  Vector2 origin;
  f32 fps = 8;
  Array<Rectangle> frames;
};

// Assets loaded into one device (textures are per device).
struct Assets {
  GfxDevice* dev = nullptr;
  const ContentLibrary* lib = nullptr;
  StrMap<TextureId> textures;
  SpriteFont font_title, font_body, font_fps;
  SpriteAnim snail_walk, shell;
  Array<TextureId> layers;
  ResourceManager* rm = nullptr;
  TextFont* big = nullptr;
  GaussianBlur blur;
  WaterShade water;
  bool effects_ready = false;

  TextureId texture(StrView path) {
    if (TextureId* t = textures.find(path)) return *t;
    Array<u8> p;
    TextureId id = 0;
    if (lib->read(path, ASSET_TEX1, p) && p.size() >= TEX1_HEADER_SIZE) {
      u32 w = p[0] | (p[1] << 8), h = p[2] | (p[3] << 8);
      if (p.size() == TEX1_HEADER_SIZE + w * h * 4) id = dev->create_texture(w, h, p.data() + TEX1_HEADER_SIZE);
    }
    if (!id) BRAIN_LOG_WARN("texture %.*s not found", (int)path.len, path.ptr);
    textures.set(path, id);
    return id;
  }

  bool record(StrView path, Record& out) {
    Array<u8> p;
    return lib->read(path, ASSET_REC1, p) && rec1_decode(p.data(), p.size(), out);
  }

  void font(StrView path, SpriteFont& f) {
    Record r;
    if (!record(path, r)) { BRAIN_LOG_WARN("font %.*s not found", (int)path.len, path.ptr); return; }
    f.load(r, texture(r.get_string("texture")));
  }

  void sprite(StrView set_path, StrView id, SpriteAnim& out) {
    Record set;
    if (!record(set_path, set)) { BRAIN_LOG_WARN("sprite set %.*s not found", (int)set_path.len, set_path.ptr); return; }
    out.texture = texture(set.get_string("ImageId"));
    for (const Record& s : set.children) {
      if (s.get_string("Id") != id) continue;
      out.origin = Vector2(s.get_float("OffsetX"), s.get_float("OffsetY"));
      out.fps = max(1.0f, s.get_float("Fps", 8));
      if (const Record* frames = s.child("Frames"))
        for (const Record& f : frames->children)
          out.frames.push(Rectangle(f.get_int("Left"), f.get_int("Top"), f.get_int("Width"), f.get_int("Height")));
    }
  }

  void load_theme(int theme) {
    layers.clear();
    for (int i = 1; i <= 5; ++i) {
      String path = String::format("images/Theme%c/back-layer%d", 'A' + theme, i);
      if (lib->find(path)) layers.push(texture(path));
    }
  }

  void load(GfxDevice* d, const ContentLibrary* l, int theme) {
    dev = d;
    lib = l;
    rm = new ResourceManager(*d, *l);
    big = rm->text_font("fonts/main-font-big");
    font("fonts/footerMessage", font_title);
    font("fonts/contactInfo", font_body);
    font("fonts/fps", font_fps);
    sprite("spriteset/anim-snails", "SnailWalk", snail_walk);
    sprite("spriteset/anim-snails", "SnailShell", shell);
    load_theme(theme);
  }
};

// Largest 16:9 rectangle centred in the target, like SnailsGame.SetupRenderViewport.
Rectangle letterbox(u32 w, u32 h) {
  if ((u64)w * VIRTUAL_H > (u64)h * VIRTUAL_W) {
    u32 vw = h * VIRTUAL_W / VIRTUAL_H;
    return Rectangle((i32)(w - vw) / 2, 0, (i32)vw, (i32)h);
  }
  u32 vh = w * VIRTUAL_H / VIRTUAL_W;
  return Rectangle(0, (i32)(h - vh) / 2, (i32)w, (i32)vh);
}

struct SceneFrame {
  f64 time = 0;
  f32 fps = 0;
  Vector2 cursor{640, 360};
  bool music = true;
  int theme = 0;
};

// `target` is the render target the scene goes to (the effects render elsewhere, then return to it).
void draw_scene(Assets& a, SpriteBatch& sb, const SceneFrame& f, TextureId target = BACKBUFFER) {
  GfxDevice& dev = *a.dev;
  // The original effects: a gray Gaussian blur (as behind the pause menu) and the water waves.
  if (!a.effects_ready) {
    a.blur.init(dev, VIRTUAL_W, VIRTUAL_H, true);
    a.water.init(dev, 256, 256);
    a.effects_ready = true;
  }
  a.water.set_timer((f32)f.time * 2.0f);  // Update() adds elapsed ms / 500 per frame
  TextureId blurred = a.blur.perform(dev, sb, a.texture("images/menus-background"), target);
  TextureId waved = a.water.perform(dev, sb, a.texture("images/leaf"), target);

  u32 tw, th;
  dev.target_size(tw, th);
  dev.set_viewport(Rectangle(0, 0, (i32)tw, (i32)th));
  dev.clear(Color(0, 0, 0, 255), true, true, 0);
  dev.set_viewport(letterbox(tw, th));
  dev.clear(Color(120, 170, 220, 255), true, false, 0);

  SpriteBatchState st;
  st.transform = Matrix::orthographic_off_center(0, (f32)VIRTUAL_W, (f32)VIRTUAL_H, 0, -1, 1);

  // Background layers, far to near, tiled horizontally with Wrap addressing and parallax.
  st.address = Address::Wrap;
  sb.begin(st);
  for (u32 i = 0; i < a.layers.size(); ++i) {
    u32 w, h;
    dev.texture_size(a.layers[i], w, h);
    i32 scroll = (i32)(f.time * 12.0 * (f64)(i + 1));
    Rectangle src(scroll, 0, (i32)VIRTUAL_W, (i32)h);
    sb.draw(a.layers[i], Vector2(0, (f32)VIRTUAL_H - (f32)h), &src, Color::white());
  }
  sb.end();

  st.address = Address::Clamp;
  sb.begin(st);
  // Snails walking along the bottom, half of them the other way (SpriteEffects.FlipHorizontally).
  const SpriteAnim& walk = a.snail_walk;
  for (int k = 0; k < 6 && !walk.frames.empty(); ++k) {
    u32 frame = (u32)(f.time * walk.fps + k * 3) % walk.frames.size();
    bool left = k & 1;
    f32 speed = 40.0f + 9.0f * (f32)k;
    f32 x = fmodf((f32)f.time * speed + (f32)k * 230.0f, (f32)VIRTUAL_W + 200.0f) - 100.0f;
    if (left) x = (f32)VIRTUAL_W - x;
    sb.draw(walk.texture, Vector2(x, 660.0f - (f32)(k % 3) * 14.0f), &walk.frames[frame], Color::white(), 0,
            walk.origin, Vector2(1, 1), left ? SPRITE_FLIP_H : SPRITE_NONE);
  }
  sb.draw(blurred, Rectangle(900, 160, 320, 180), nullptr, Color::white());
  sb.draw(waved, Rectangle(60, 160, 200, 200), nullptr, Color::white());
  // A spinning shell under the cursor.
  if (!a.shell.frames.empty())
    sb.draw(a.shell.texture, f.cursor, &a.shell.frames[0], Color::white(), (f32)f.time * 2.0f,
            Vector2((f32)a.shell.frames[0].width / 2, (f32)a.shell.frames[0].height / 2), Vector2(1.5f, 1.5f));

  // Text in the original XNA sprite fonts.
  const char* title = "Snails native port - phase 2 viewer";
  Vector2 ts = a.font_title.measure(title);
  a.font_title.draw(sb, title, Vector2(640.0f - ts.x, 40.0f), Color(40, 30, 20, 255), 0, Vector2(), Vector2(2, 2));
  if (a.big) {  // the game's own bitmap font (TextFont), centred like the original's TextHorizontalAlign.Center
    a.big->draw(sb, "Help the snails reach the exit!", Rectangle(0, 170, (i32)VIRTUAL_W, 60), TextFont::HAlign::Center,
                Color(255, 255, 255, 255));
  }
  char help[160];
  snprintf(help, sizeof help, "Theme %c   1-4 theme   M music %s   F full screen   click: sound   Esc quit",
           'A' + f.theme, f.music ? "on" : "off");
  Vector2 hs = a.font_body.measure(help);
  a.font_body.draw(sb, help, Vector2(640.0f - hs.x / 2, 110.0f), Color(20, 20, 20, 255));
  char fps[32];
  snprintf(fps, sizeof fps, "%.0f fps", (double)f.fps);
  a.font_fps.draw(sb, fps, Vector2(12, 8), Color::white());
  sb.end();
}

int compare(const ContentLibrary& lib, const char* out_dir) {
  SceneFrame f;
  f.time = 3.25;
  f.fps = 60;
  f.cursor = Vector2(900, 420);

  SoftDevice soft(VIRTUAL_W, VIRTUAL_H);
  Assets sa;
  sa.load(&soft, &lib, 0);
  SpriteBatch ssb(soft);
  draw_scene(sa, ssb, f);
  Array<u8> sp;
  u32 w, h;
  soft.read_pixels(sp, w, h);

  GfxDevice& metal = *plat::gfx_device();
  Assets ma;
  ma.load(&metal, &lib, 0);
  TextureId rt = metal.create_render_target(VIRTUAL_W, VIRTUAL_H, true);
  metal.begin_frame();
  metal.set_render_target(rt);
  SpriteBatch msb(metal);
  draw_scene(ma, msb, f, rt);
  Array<u8> mp;
  u32 mw, mh;
  metal.read_pixels(mp, mw, mh);
  metal.set_render_target(BACKBUFFER);

  u32 differ = 0, max_diff = 0, large = 0;
  Image diff;
  diff.width = w;
  diff.height = h;
  diff.rgba.resize(w * h * 4);
  for (u32 i = 0; i < w * h; ++i) {
    u32 d = 0;
    for (int c = 0; c < 4; ++c) {
      i32 x = (i32)sp[i * 4 + c] - (i32)mp[i * 4 + c];
      d = max(d, (u32)(x < 0 ? -x : x));
    }
    if (d) ++differ;
    if (d > 2) ++large;
    max_diff = max(max_diff, d);
    u8 v = (u8)min(255u, d * 32);
    diff.rgba[i * 4] = diff.rgba[i * 4 + 1] = diff.rgba[i * 4 + 2] = v;
    diff.rgba[i * 4 + 3] = 255;
  }
  dir_create_all(out_dir);
  Image img;
  img.width = w;
  img.height = h;
  Array<u8> png;
  img.rgba = sp;
  png_encode(img, png);
  file_write_atomic(String::format("%s/soft.png", out_dir).c_str(), png.data(), png.size());
  img.rgba = mp;
  png_encode(img, png);
  file_write_atomic(String::format("%s/metal.png", out_dir).c_str(), png.data(), png.size());
  png_encode(diff, png);
  file_write_atomic(String::format("%s/diff.png", out_dir).c_str(), png.data(), png.size());
  f64 pct = 100.0 * differ / (w * h);
  f64 large_pct = 100.0 * large / (w * h);
  printf("compare: %u of %u pixels differ (%.3f%%), max channel difference %u; %u pixels differ by more than 2\n",
         differ, w * h, pct, max_diff, large);
  // Two expected sources of difference: filtering precision (GPUs blend texels with limited weight
  // precision: +-1), and coverage ties where a pixel centre lies exactly on a sprite edge (sprites at
  // half-pixel positions; the GPU snaps vertices to fixed point, the reference does not).
  bool ok = mw == w && mh == h && large_pct < 0.05;
  printf("compare: %s (images in %s)\n", ok ? "PASS" : "FAIL", out_dir);
  return ok ? 0 : 1;
}

void audio_callback(f32* out, u32 frames, void* user) { ((Mixer*)user)->mix(out, frames); }

}  // namespace

int main(int argc, char** argv) {
  bool use_soft = false;
  const char* compare_dir = nullptr;
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--soft")) use_soft = true;
    else if (!strcmp(argv[i], "--compare") && i + 1 < argc) compare_dir = argv[++i];
    else {
      fprintf(stderr, "usage: snails-viewer [--soft] [--compare DIR]\n");
      return 2;
    }
  }
  plat::Config cfg;
  cfg.title = "Snails viewer";
  if (!plat::init(cfg)) return 1;
  ContentLibrary lib;
  u32 packs = lib.load_all(plat::content_dir());
  if (!packs) {
    BRAIN_LOG_ERROR("no packs in %s (run 'make content' or set SNAILS_CONTENT)", plat::content_dir());
    plat::shutdown();
    return 1;
  }
  if (compare_dir) {
    int rc = compare(lib, compare_dir);
    plat::shutdown();
    return rc;
  }

  GfxDevice& metal = *plat::gfx_device();
  SoftDevice* soft = use_soft ? new SoftDevice(VIRTUAL_W, VIRTUAL_H) : nullptr;
  Assets assets;
  SceneFrame f;
  assets.load(soft ? (GfxDevice*)soft : &metal, &lib, f.theme);
  SpriteBatch sb(*assets.dev);
  SpriteBatch present_sb(metal);
  TextureId soft_tex = soft ? metal.create_texture(VIRTUAL_W, VIRTUAL_H, nullptr) : 0;

  Mixer mixer(48000);
  Array<u8> music;
  Sound click;
  {
    Array<u8> p;
    if (lib.read("sfx/menu-item-selected", ASSET_SND1, p)) sound_from_payload(p.data(), p.size(), click);
    if (lib.read("musics/garden-theme-song", ASSET_MUS1, music)) mixer.play_music(music.data(), music.size(), true);
    mixer.set_music_volume(0.6f);
    if (!plat::audio_start(48000, audio_callback, &mixer)) BRAIN_LOG_WARN("no audio output");
  }

  bool prev_left = false, prev_a = false;
  u8 prev_keys[32] = {};
  f64 start = plat::time_seconds(), last = start;
  f32 fps_avg = 60;
  while (plat::poll_events()) {
    f64 now = plat::time_seconds();
    f32 dt = (f32)(now - last);
    last = now;
    if (dt > 0) fps_avg = fps_avg * 0.95f + (1.0f / dt) * 0.05f;
    f.time = now - start;
    f.fps = fps_avg;

    const plat::KeyboardState& kb = plat::keyboard();
    auto pressed = [&](u8 k) { return kb.is_down(k) && !((prev_keys[k >> 3] >> (k & 7)) & 1); };
    if (pressed(plat::keys::Escape)) break;
    for (int t = 0; t < 4; ++t)
      if (pressed((u8)('1' + t)) && f.theme != t) {
        f.theme = t;
        assets.load_theme(t);
      }
    if (pressed('M')) {
      f.music = !f.music;
      mixer.pause_music(!f.music);
    }
    if (pressed('F')) plat::set_fullscreen(!plat::is_fullscreen());
    memcpy(prev_keys, kb.down, sizeof prev_keys);

    // Mouse in virtual coordinates (undo the letterbox).
    u32 bw, bh;
    metal.target_size(bw, bh);
    Rectangle lb = letterbox(bw, bh);
    const plat::MouseState& m = plat::mouse();
    f.cursor = Vector2((f32)(m.x - lb.x) * VIRTUAL_W / (f32)lb.width, (f32)(m.y - lb.y) * VIRTUAL_H / (f32)lb.height);
    const plat::GamePadState& pad = plat::gamepad(0);
    if (pad.connected) f.cursor += Vector2(pad.left_x, -pad.left_y) * 8.0f;
    bool a_down = pad.connected && (pad.buttons & plat::buttons::A);
    if ((m.left && !prev_left) || (a_down && !prev_a)) {
      f32 pan = (f.cursor.x / (f32)VIRTUAL_W) * 2.0f - 1.0f;
      mixer.play(&click, 1.0f, (f.cursor.y / (f32)VIRTUAL_H) - 0.5f, pan);
    }
    prev_left = m.left;
    prev_a = a_down;

    metal.begin_frame();
    if (soft) {
      draw_scene(assets, sb, f);
      metal.update_texture(soft_tex, soft->backbuffer_pixels());
      metal.set_render_target(BACKBUFFER);
      metal.clear(Color(0, 0, 0, 255), true, true, 0);
      SpriteBatchState st;
      st.blend = BlendMode::Opaque;
      st.transform = Matrix::orthographic_off_center(0, (f32)bw, (f32)bh, 0, -1, 1);
      present_sb.begin(st);
      present_sb.draw(soft_tex, lb, nullptr, Color::white());
      present_sb.end();
    } else {
      metal.set_render_target(BACKBUFFER);
      draw_scene(assets, sb, f);
    }
    metal.end_frame();
  }
  plat::audio_stop();
  delete soft;
  plat::shutdown();
  return 0;
}
