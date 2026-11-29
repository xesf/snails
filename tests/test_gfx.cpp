#include <stdlib.h>
#include <string.h>

#include "codec/codec.h"
#include "core/file.h"
#include "gfx/soft_device.h"
#include "gfx/sprite_batch.h"
#include "gfx/sprite_font.h"
#include "test.h"

using namespace brain;

// Projection for a w x h target: Ortho(0, w, h, 0), as the game uses for 1280 x 720.
static SpriteBatchState ortho(u32 w, u32 h) {
  SpriteBatchState s;
  s.transform = Matrix::orthographic_off_center(0, (f32)w, (f32)h, 0, -1, 1);
  return s;
}

static const u8* px(const Array<u8>& rgba, u32 w, u32 x, u32 y) { return &rgba[(y * w + x) * 4]; }

static Array<u8> numbered_texture(u32 w, u32 h) {
  Array<u8> t;
  t.resize(w * h * 4);
  for (u32 i = 0; i < w * h; ++i) {
    t[i * 4 + 0] = (u8)(10 + i * 13);
    t[i * 4 + 1] = (u8)(200 - i * 7);
    t[i * 4 + 2] = (u8)(i * 29);
    t[i * 4 + 3] = 255;
  }
  return t;
}

TEST(gfx_one_to_one_copy_is_exact) {
  SoftDevice dev(16, 16);
  Array<u8> tex = numbered_texture(4, 4);
  TextureId t = dev.create_texture(4, 4, tex.data());
  SpriteBatch sb(dev);
  const Filter filters[2] = {Filter::Linear, Filter::Point};
  for (Filter f : filters) {
    dev.clear(Color(0, 0, 0, 255), true, false, 0);
    SpriteBatchState st = ortho(16, 16);
    st.filter = f;
    sb.begin(st);
    sb.draw(t, Vector2(2, 3), nullptr, Color::white());
    sb.end();
    Array<u8> out;
    u32 w, h;
    dev.read_pixels(out, w, h);
    bool same = true;
    for (u32 y = 0; y < 4; ++y)
      for (u32 x = 0; x < 4; ++x)
        if (memcmp(px(out, w, x + 2, y + 3), &tex[(y * 4 + x) * 4], 4) != 0) same = false;
    CHECK(same);
    CHECK(px(out, w, 1, 3)[0] == 0 && px(out, w, 6, 3)[0] == 0 && px(out, w, 2, 2)[0] == 0);  // nothing outside
  }
}

TEST(gfx_flip_and_source_rect) {
  SoftDevice dev(8, 8);
  Array<u8> tex = numbered_texture(4, 4);
  TextureId t = dev.create_texture(4, 4, tex.data());
  SpriteBatch sb(dev);
  sb.begin(ortho(8, 8));
  Rectangle src(1, 1, 2, 2);
  sb.draw(t, Vector2(0, 0), &src, Color::white(), 0, Vector2(), Vector2(1, 1), SPRITE_FLIP_H);
  sb.end();
  Array<u8> out;
  u32 w, h;
  dev.read_pixels(out, w, h);
  CHECK(memcmp(px(out, w, 0, 0), &tex[(1 * 4 + 2) * 4], 4) == 0);  // left column shows source x = 2
  CHECK(memcmp(px(out, w, 1, 1), &tex[(2 * 4 + 1) * 4], 4) == 0);
}

TEST(gfx_rotation_and_origin) {
  SoftDevice dev(8, 8);
  Array<u8> tex = numbered_texture(2, 2);
  TextureId t = dev.create_texture(2, 2, tex.data());
  SpriteBatch sb(dev);
  SpriteBatchState st = ortho(8, 8);
  st.filter = Filter::Point;
  sb.begin(st);
  // Rotate 90 degrees clockwise on screen about the sprite centre, centred on (4, 4).
  sb.draw(t, Vector2(4, 4), nullptr, Color::white(), math_helper::PI_OVER_2, Vector2(1, 1));
  sb.end();
  Array<u8> out;
  u32 w, h;
  dev.read_pixels(out, w, h);
  // Texel (0,0) (top-left) ends up top-right; texel (0,1) (bottom-left) ends up top-left.
  CHECK(memcmp(px(out, w, 4, 3), &tex[0], 4) == 0);
  CHECK(memcmp(px(out, w, 3, 3), &tex[2 * 4], 4) == 0);
}

TEST(gfx_alpha_blend_matches_xna) {
  SoftDevice dev(4, 4);
  const u8 half_red[4] = {128, 0, 0, 128};  // premultiplied
  TextureId t = dev.create_texture(1, 1, half_red);
  dev.clear(Color(0, 0, 255, 255), true, false, 0);
  SpriteBatch sb(dev);
  sb.begin(ortho(4, 4));
  sb.draw(t, Rectangle(0, 0, 4, 4), nullptr, Color::white());
  sb.end();
  Array<u8> out;
  u32 w, h;
  dev.read_pixels(out, w, h);
  // AlphaBlend = (One, InverseSourceAlpha): r = 128, b = 255 * (1 - 128/255) = 127.
  const u8* p = px(out, w, 1, 1);
  CHECK(p[0] == 128 && p[1] == 0 && p[2] == 127 && p[3] == 255);
}

TEST(gfx_light_mask_opens_holes) {
  // LightManager's BlendState: ReverseSubtract, (DestinationAlpha, One): dst - src * dst.a.
  SoftDevice dev(4, 4);
  const u8 mask[4] = {255, 255, 255, 255};
  TextureId t = dev.create_texture(1, 1, mask);
  dev.clear(Color(0, 0, 0, 200), true, false, 0);
  SpriteBatch sb(dev);
  SpriteBatchState st = ortho(4, 4);
  st.blend = BlendMode::LightMask;
  sb.begin(st);
  sb.draw(t, Rectangle(0, 0, 2, 4), nullptr, Color(128, 128, 128, 128));
  sb.end();
  Array<u8> out;
  u32 w, h;
  dev.read_pixels(out, w, h);
  // Left: alpha 200 - 128 * 200/255 = 100 (rounded); colour stays 0. Right: untouched.
  const u8* l = px(out, w, 0, 1);
  const u8* r = px(out, w, 3, 1);
  CHECK(l[0] == 0 && l[3] >= 99 && l[3] <= 101);
  CHECK(r[0] == 0 && r[3] == 200);
}

TEST(gfx_tint_multiplies_texels) {
  SoftDevice dev(2, 2);
  const u8 white[4] = {255, 255, 255, 255};
  TextureId t = dev.create_texture(1, 1, white);
  SpriteBatch sb(dev);
  SpriteBatchState st = ortho(2, 2);
  st.blend = BlendMode::Opaque;
  sb.begin(st);
  sb.draw(t, Rectangle(0, 0, 2, 2), nullptr, Color(255, 128, 0, 255) * 0.5f);  // premultiplied fade
  sb.end();
  Array<u8> out;
  u32 w, h;
  dev.read_pixels(out, w, h);
  CHECK(out[0] == 127 && out[1] == 64 && out[2] == 0 && out[3] == 127);
}

TEST(gfx_scissor_and_cull) {
  SoftDevice dev(8, 8);
  const u8 white[4] = {255, 255, 255, 255};
  TextureId t = dev.create_texture(1, 1, white);
  SpriteBatch sb(dev);
  dev.set_scissor(true, Rectangle(2, 2, 2, 2));
  sb.begin(ortho(8, 8));
  sb.draw(t, Rectangle(0, 0, 8, 8), nullptr, Color::white());
  sb.end();
  dev.set_scissor(false, Rectangle());
  Array<u8> out;
  u32 w, h;
  dev.read_pixels(out, w, h);
  u32 lit = 0;
  for (u32 i = 0; i < 64; ++i) lit += out[i * 4] == 255;
  CHECK(lit == 4 && px(out, w, 2, 2)[0] == 255);

  // A sprite mirrored with a negative scale is culled, like XNA's CullCounterClockwise default.
  dev.clear(Color(0, 0, 0, 0), true, false, 0);
  sb.begin(ortho(8, 8));
  sb.draw(t, Vector2(6, 0), nullptr, Color::white(), 0, Vector2(), Vector2(-4, 4));
  sb.end();
  dev.read_pixels(out, w, h);
  CHECK(px(out, w, 4, 1)[0] == 0);
  SpriteBatchState nocull = ortho(8, 8);
  nocull.cull = Cull::None;
  sb.begin(nocull);
  sb.draw(t, Vector2(6, 0), nullptr, Color::white(), 0, Vector2(), Vector2(-4, 4));
  sb.end();
  dev.read_pixels(out, w, h);
  CHECK(px(out, w, 4, 1)[0] == 255 && px(out, w, 6, 1)[0] == 0);
}

TEST(gfx_stencil_mask) {
  SoftDevice dev(8, 8);
  // Mask texture: left half opaque, right half fully transparent.
  u8 mask[2 * 4] = {255, 255, 255, 255, 0, 0, 0, 0};
  TextureId m = dev.create_texture(2, 1, mask);
  const u8 green[4] = {0, 255, 0, 255};
  TextureId g = dev.create_texture(1, 1, green);
  dev.clear(Color(0, 0, 0, 255), true, true, 0);
  SpriteBatch sb(dev);
  SpriteBatchState write = ortho(8, 8);
  write.program = Program::AlphaTest;
  write.stencil = StencilMode::Write;
  write.stencil_ref = 1;
  write.filter = Filter::Point;
  sb.begin(write);
  sb.draw(m, Rectangle(0, 0, 8, 8), nullptr, Color::white());
  sb.end();
  dev.clear(Color(0, 0, 0, 255), true, false, 0);
  SpriteBatchState test = ortho(8, 8);
  test.stencil = StencilMode::Equal;
  test.stencil_ref = 1;
  sb.begin(test);
  sb.draw(g, Rectangle(0, 0, 8, 8), nullptr, Color::white());
  sb.end();
  Array<u8> out;
  u32 w, h;
  dev.read_pixels(out, w, h);
  CHECK(px(out, w, 1, 4)[1] == 255 && px(out, w, 6, 4)[1] == 0);
}

TEST(gfx_render_target) {
  SoftDevice dev(4, 4);
  TextureId rt = dev.create_render_target(2, 2, false);
  dev.set_render_target(rt);
  dev.clear(Color(10, 20, 30, 255), true, false, 0);
  dev.set_render_target(BACKBUFFER);
  SpriteBatch sb(dev);
  SpriteBatchState st = ortho(4, 4);
  st.blend = BlendMode::Opaque;
  sb.begin(st);
  sb.draw(rt, Vector2(1, 1), nullptr, Color::white());
  sb.end();
  Array<u8> out;
  u32 w, h;
  dev.read_pixels(out, w, h);
  CHECK(px(out, w, 2, 2)[0] == 10 && px(out, w, 2, 2)[2] == 30 && px(out, w, 0, 0)[0] == 0);
}

TEST(sprite_font_layout) {
  Record r("SpriteFont");
  r.add("lineSpacing", FieldValue::int32(10));
  r.add("spacing", FieldValue::float64(1));
  struct { u32 ch; i32 x; f32 left, adv, right; } gl[] = {{'A', 0, 1, 5, 1}, {'B', 8, -1, 4, 0}};
  for (auto& g : gl) {
    Record& c = r.add_child("Glyph");
    c.add("char", FieldValue::character(g.ch));
    c.add("x", FieldValue::int32(g.x));
    c.add("width", FieldValue::int32(6));
    c.add("height", FieldValue::int32(8));
    c.add("leftBearing", FieldValue::float64(g.left));
    c.add("advance", FieldValue::float64(g.adv));
    c.add("rightBearing", FieldValue::float64(g.right));
  }
  SpriteFont f;
  CHECK(f.load(r, 0));
  // "AB": A at max(1,0) = 1, ends at 1+5+1 = 7; B at 7 + spacing 1 - 1 = 7, ends at 11.
  Vector2 m = f.measure("AB");
  CHECK(m.x == 11 && m.y == 10);
  CHECK(f.measure("A\nAB").y == 20);
  CHECK(f.glyph('Z') == nullptr);
}

// Regression scene: rotation, scaling, linear filtering, wrap addressing and blending together.
// Compared against tests/golden/scene.png; set SNAILS_UPDATE_GOLDEN=1 to rewrite it after an
// intended change (and check the new image by eye).
TEST(gfx_golden_scene) {
  SoftDevice dev(64, 48);
  Array<u8> tex = numbered_texture(8, 8);
  for (u32 i = 0; i < 64; ++i) tex[i * 4 + 3] = (u8)(i % 3 == 0 ? 128 : 255);
  for (u32 i = 0; i < 64; ++i)
    for (int c = 0; c < 3; ++c) tex[i * 4 + c] = (u8)(tex[i * 4 + c] * tex[i * 4 + 3] / 255);
  TextureId t = dev.create_texture(8, 8, tex.data());
  dev.clear(Color(30, 40, 50, 255), true, false, 0);
  SpriteBatch sb(dev);
  SpriteBatchState st = ortho(64, 48);
  st.address = Address::Wrap;
  sb.begin(st);
  Rectangle tiled(0, 0, 24, 16);
  sb.draw(t, Vector2(2, 2), &tiled, Color::white());
  sb.draw(t, Vector2(40, 24), nullptr, Color(255, 255, 255, 255) * 0.75f, 0.5f, Vector2(4, 4), Vector2(2.5f, 1.5f));
  sb.draw(t, Rectangle(10, 26, 20, 18), nullptr, Color(255, 200, 100, 255), -0.2f, Vector2(4, 4), SPRITE_FLIP_V);
  sb.end();
  Array<u8> out;
  u32 w, h;
  dev.read_pixels(out, w, h);
  Image img;
  img.width = w;
  img.height = h;
  img.rgba = out;
  const char* path = SNAILS_SOURCE_DIR "/tests/golden/scene.png";
  if (getenv("SNAILS_UPDATE_GOLDEN")) {
    Array<u8> png;
    png_encode(img, png);
    CHECK(file_write_atomic(path, png.data(), png.size()));
    printf("  (golden image written: %s)\n", path);
    return;
  }
  Array<u8> bytes;
  Image golden;
  CHECK(file_read(path, bytes) && png_decode(bytes.data(), bytes.size(), golden));
  CHECK(golden.width == w && golden.height == h && memcmp(golden.rgba.data(), out.data(), out.size()) == 0);
}

#include "gfx/effects.h"

TEST(gaussian_blur_kernel_and_flat_image) {
  SoftDevice dev(32, 32);
  GaussianBlur blur;
  blur.init(dev, 32, 32, false);
  f32 sum = 0;
  for (u32 i = 0; i < BLUR_TAPS; ++i) sum += blur.kernel()[i];
  CHECK(fabsf(sum - 1.0f) < 1e-5f);
  CHECK(blur.kernel()[0] == blur.kernel()[14] && blur.kernel()[7] > blur.kernel()[6]);
  // A flat image stays flat; the gray variant averages the channels.
  Array<u8> flat;
  for (u32 i = 0; i < 16 * 16; ++i) { flat.push(90); flat.push(150); flat.push(210); flat.push(255); }
  TextureId src = dev.create_texture(16, 16, flat.data());
  SpriteBatch sb(dev);
  TextureId out = blur.perform(dev, sb, src);
  dev.set_render_target(out);
  Array<u8> px;
  u32 w, h;
  dev.read_pixels(px, w, h);
  CHECK(w == 16 && h == 16);
  const u8* c = &px[(8 * 16 + 8) * 4];
  CHECK(abs(c[0] - 90) <= 1 && abs(c[1] - 150) <= 1 && abs(c[2] - 210) <= 1 && c[3] >= 254);
  GaussianBlur gray;
  gray.init(dev, 32, 32, true);
  dev.set_render_target(gray.perform(dev, sb, src));
  dev.read_pixels(px, w, h);
  c = &px[(8 * 16 + 8) * 4];
  CHECK(c[0] == c[1] && c[1] == c[2] && abs(c[0] - 150) <= 1);
}

TEST(water_shade_moves_rows) {
  SoftDevice dev(8, 8);
  Array<u8> stripes;  // each row its own colour
  for (u32 y = 0; y < 64; ++y)
    for (u32 x = 0; x < 64; ++x) { stripes.push((u8)(y * 4)); stripes.push(0); stripes.push(0); stripes.push(255); }
  TextureId src = dev.create_texture(64, 64, stripes.data());
  WaterShade water;
  water.init(dev, 64, 64);
  SpriteBatch sb(dev);
  water.set_timer(1.0f);
  dev.set_render_target(water.perform(dev, sb, src));
  Array<u8> px;
  u32 w, h;
  dev.read_pixels(px, w, h);
  u32 moved = 0;
  for (u32 x = 0; x < 64; ++x) moved += px[(32 * 64 + x) * 4] != stripes[(32 * 64 + x) * 4];
  CHECK(moved > 0);  // the y wave displaces sampling by up to 0.002 * 64 texels
}
