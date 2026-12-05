// MatrixRain — рисунок и движение цифрового дождя. Независимая от Win32 часть.
#pragma once
#include <cstdint>

namespace rain {
using Pixel = std::uint32_t;              // 0x00RRGGBB, для 32-битного DIB
constexpr int maxWidth = 1440;
constexpr int maxHeight = 900;

struct Settings {
    int speed = 1;                       // 0, 1 или 2
    int density = 1;
};

// Собственный штриховой алфавит. Пара цифр задаёт точку (x, y) в сетке 0…9.
// Соседние точки соединены отрезком, пробел поднимает перо.
inline constexpr const char* shapes[] = {
    "118163 5355543829",                 // ア
    "71045318 5459",                     // イ
    "4152 138372657738",                 // ウ
    "1272 4247 1787",                    // エ
    "1383 616859 64553718",              // オ
    "1383766757 4135543728",             // カ
    "1262 1474 3158",                    // キ
    "41332516 338372655738",             // ク
    "31432415 2383 63655638",            // ケ
    "12828717",                          // コ
    "1383 3135 7174665738",              // サ
    "1223 1425 18865381",                // シ
    "12716455463718 5588",               // ス
    "148366 31365577",                   // セ
    "1224 8174655738",                   // ソ
    "41332415 33837265563718 3455",      // タ
    "7123 1585 5355563728",              // チ
    "1325 4354 8275665728",              // ツ
    "2272 1484 5456564738",              // テ
    "4149 445577",                       // ト
    "1383 5154564738",                   // ナ
    "2272 1787",                         // ニ
    "12716355463718 345577",             // ヌ
    "4132 23736455463718 5459 6577",     // ネ
    "716455463718",                      // ノ
    "344516 647587",                     // ハ
    "22263677 7425",                     // ヒ
    "12827465563728",                    // フ
    "1634445688",                        // ヘ
    "1383 515958 344616 647587",         // ホ
    "12826546 345668",                   // マ
    "2273 2475 2778",                    // ミ
    "516335172777 657687",               // ム
    "716455463718 345577",               // メ
    "2272 1484 42465777",                // モ
    "14138365 3158",                     // ヤ
    "227276 1787",                       // ユ
    "12727717 2474",                     // ヨ
    "2272 148473655637",                 // ラ
    "2225 7175664738",                   // リ
    "3235362718 51577785",               // ル
    "2128386674",                        // レ
    "1282871712",                        // ロ
    "1215 12827465563728",               // ワ
    "12827465563728 2474",               // ヲ
    "122333 182857667381",               // ン
    "316172773858272231 2762",           // 0
    "23414148 2878",                     // 1
    "123161727364271878",                // 2
    "123161727354 54757768382817",       // 3
    "616815 1585",                       // 4
    "7132222464757768382817",            // 5
    "613122262738687775642435",          // 6
    "1272645548",                        // 7
    "31617273645434232231 347475776838272534", // 8
    "746434232231617274776838",          // 9
    "1383 1676", "244464 4246", "7128", "214368", "7124", "3334 3637"
};
constexpr int kanaCount = 46;
constexpr int glyphCount = static_cast<int>(sizeof(shapes) / sizeof(shapes[0]));

struct Face {
    int width, height, pitch;
};
constexpr Face frontFace{12, 17, 14};
constexpr Face backFace{8, 11, 10};
constexpr int maxTexels = frontFace.width * frontFace.height;

struct Sprite {
    std::uint8_t alpha[maxTexels];
};

// Растеризуем каждый знак один раз. Маска включает тонкую линию и мягкий ореол.
inline void rasterize(Sprite& sprite, Face face, const char* path) {
    for (int y = 0; y < face.height; ++y) {
        for (int x = 0; x < face.width; ++x) {
            float nearest = 10000.f;
            float previousX = 0, previousY = 0;
            bool penDown = false;
            for (const char* p = path; *p; ) {
                if (*p == ' ') { penDown = false; ++p; continue; }
                float nextX = 1.1f + (*p++ - '0') * (face.width - 2.2f) / 9.f;
                float nextY = 1.3f + (*p++ - '0') * (face.height - 3.0f) / 9.f;
                if (penDown) {
                    float dx = nextX - previousX, dy = nextY - previousY;
                    float px = x + .5f - previousX, py = y + .5f - previousY;
                    float length2 = dx * dx + dy * dy;
                    float t = length2 > 0 ? (px * dx + py * dy) / length2 : 0.f;
                    t = t < 0 ? 0 : (t > 1 ? 1 : t);
                    px -= t * dx; py -= t * dy;
                    float d2 = px * px + py * py;
                    if (d2 < nearest) nearest = d2;
                }
                previousX = nextX; previousY = nextY; penDown = true;
            }
            float core = 1.f - nearest / (face.width > 8 ? 1.50f : .93f);
            float glow = 1.f - nearest / (face.width > 8 ? 6.8f : 3.5f);
            float opacity = .84f * (core > 0 ? core : 0) + .16f * (glow > 0 ? glow : 0);
            sprite.alpha[y * face.width + x] = static_cast<std::uint8_t>(opacity * 255.f);
        }
    }
}

struct Atlas {
    Sprite front[glyphCount], back[glyphCount];
    void build() {
        for (int i = 0; i < glyphCount; ++i) {
            rasterize(front[i], frontFace, shapes[i]);
            rasterize(back[i], backFace, shapes[i]);
        }
    }
};

struct Random {
    std::uint32_t state;
    std::uint32_t next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    int below(int limit) { return static_cast<int>(next() % static_cast<unsigned>(limit)); }
    float unit() { return (next() >> 8) * (1.f / 16777216.f); }
    std::uint8_t sign() {
        int n = below(100);
        int glyph = n < 72 ? below(kanaCount) :
                    n < 94 ? kanaCount + below(10) : kanaCount + 10 + below(glyphCount - kanaCount - 10);
        return static_cast<std::uint8_t>(glyph | (below(2) ? 0x80 : 0)); // зеркальный вариант
    }
};

constexpr int ringSize = 64;            // больше максимальной длины следа
constexpr int maxLanes = maxWidth / backFace.pitch + 3;

struct Lane {
    int x, length, phase;
    float head, velocity, brightness, mutationIn;
    std::uint8_t signs[ringSize];
};
struct Layer {
    Lane lanes[maxLanes];
    int count;
    bool near;
    Face face;
};

// Рисуем только видимую часть знака. Дальний и ближний свет смешиваются по максимуму.
inline void stamp(Pixel* pixels, int width, int height, int x, int y,
                  const Sprite* sprites, Face face, std::uint8_t sign,
                  unsigned r, unsigned g, unsigned b) {
    if (x >= width || y >= height || x + face.width <= 0 || y + face.height <= 0) return;
    const auto& a = sprites[sign & 0x7f].alpha;
    int x0 = x < 0 ? -x : 0, y0 = y < 0 ? -y : 0;
    int x1 = face.width < width - x ? face.width : width - x;
    int y1 = face.height < height - y ? face.height : height - y;
    bool mirror = (sign & 0x80) != 0;
    for (int j = y0; j < y1; ++j) {
        Pixel* row = pixels + (y + j) * width + (x + x0);
        int source = j * face.width + (mirror ? face.width - 1 - x0 : x0);
        for (int i = x0; i < x1; ++i, ++row, source += mirror ? -1 : 1) {
            unsigned alpha = a[source];
            if (!alpha) continue;
            unsigned red = (r * alpha + 127) / 255;
            unsigned green = (g * alpha + 127) / 255;
            unsigned blue = (b * alpha + 127) / 255;
            Pixel old = *row;
            unsigned oldR = (old >> 16) & 255, oldG = (old >> 8) & 255, oldB = old & 255;
            *row = ((red > oldR ? red : oldR) << 16) |
                   ((green > oldG ? green : oldG) << 8) | (blue > oldB ? blue : oldB);
        }
    }
}

struct Scene {
    int width, height;
    Settings settings;
    Random rng;
    Layer back, front;

    void restart(Lane& lane, const Layer& layer, bool initial) {
        int rows = height / layer.face.height + 1;
        lane.length = layer.near ? 9 + rng.below(28) : 7 + rng.below(17);
        if (lane.length > rows * 2 / 3 + 4) lane.length = rows * 2 / 3 + 4;
        lane.velocity = layer.near ? 6.5f + 15.f * rng.unit() : 3.5f + 7.5f * rng.unit();
        lane.brightness = layer.near ? .66f + .34f * rng.unit() : .48f + .48f * rng.unit();
        lane.head = initial ? rng.unit() * (rows + lane.length + 9) - 9.f : -1.f - rng.unit() * 14.f;
        lane.phase = rng.below(layer.face.height);
        lane.mutationIn = .08f + rng.unit() * .28f;
        for (auto& sign : lane.signs) sign = rng.sign();
    }

    void initLayer(Layer& layer, bool near) {
        layer.near = near;
        layer.face = near ? frontFace : backFace;
        layer.count = 0;
        // Отдельный поток на дорожке. Смещение дальних дорожек создаёт глубину.
        constexpr int occupancy[] = {42, 68, 94};
        int pitch = layer.face.pitch;
        for (int x = (near ? 0 : -pitch / 2); x < width; x += pitch) {
            if (rng.below(100) >= occupancy[settings.density]) continue;
            Lane& lane = layer.lanes[layer.count++];
            lane.x = x;
            restart(lane, layer, true);
        }
    }

    void reset(int w, int h, std::uint32_t seed, Settings prefs = {}) {
        width = w; height = h; settings = prefs;
        rng.state = seed ? seed : 1;
        initLayer(back, false); initLayer(front, true);
    }

    void advance(float seconds) {
        constexpr float speeds[] = {.60f, 1.f, 1.65f};
        float dt = seconds * speeds[settings.speed];
        Layer* layers[] = {&back, &front};
        for (Layer* layer : layers) {
            for (int i = 0; i < layer->count; ++i) {
                Lane& lane = layer->lanes[i];
                int previous = static_cast<int>(lane.head);
                lane.head += dt * lane.velocity;
                int head = static_cast<int>(lane.head);
                if (head - lane.length > height / layer->face.height + 1) {
                    restart(lane, *layer, false);
                    continue;
                }
                for (int row = previous + 1; row <= head; ++row)
                    lane.signs[static_cast<unsigned>(row) % ringSize] = rng.sign();
                lane.mutationIn -= dt;
                if (lane.mutationIn <= 0) {
                    int row = head - rng.below(lane.length);
                    lane.signs[static_cast<unsigned>(row) % ringSize] = rng.sign();
                    lane.mutationIn = .09f + rng.unit() * .26f;
                }
            }
        }
    }

    void drawLayer(Pixel* pixels, const Layer& layer, const Sprite* sprites) const {
        Face face = layer.face;
        for (int i = 0; i < layer.count; ++i) {
            const Lane& lane = layer.lanes[i];
            if (lane.head < 0) continue;
            int head = static_cast<int>(lane.head);
            float fraction = lane.head - head;
            for (int trail = 0; trail < lane.length; ++trail) {
                int row = head - trail;
                int y = row * face.height - lane.phase;
                if (y + face.height <= 0) break;
                if (y >= height) continue;
                float fade = 1.f - (trail + fraction) / lane.length;
                float light = lane.brightness * fade * (.60f + .40f * fade);
                unsigned r, g, b;
                if (layer.near) {
                    float hot = trail == 0 ? .82f + .18f * fraction :
                                trail == 1 ? .58f * (1.f - fraction) : 0.f;
                    r = static_cast<unsigned>(light * (15 + 205 * hot));
                    g = static_cast<unsigned>(light * (211 + 44 * hot));
                    b = static_cast<unsigned>(light * (72 + 158 * hot));
                } else {
                    float hot = trail == 0 ? 1.f : 0.f;
                    r = static_cast<unsigned>(light * (5 + 19 * hot));
                    g = static_cast<unsigned>(light * (88 + 43 * hot));
                    b = static_cast<unsigned>(light * (43 + 22 * hot));
                }
                auto sign = lane.signs[static_cast<unsigned>(row) % ringSize];
                stamp(pixels, width, height, lane.x, y, sprites, face, sign, r, g, b);
            }
        }
    }

    void draw(Pixel* pixels, const Atlas& atlas) const {
        int count = width * height;
        for (int i = 0; i < count; ++i) pixels[i] = 0;
        drawLayer(pixels, back, atlas.back);
        drawLayer(pixels, front, atlas.front);
    }
};

// Миниатюре даём достаточно знаков, а для большого экрана ограничиваем работу за кадр.
// Один коэффициент по обеим осям сохраняет пропорции каждой буквы.
inline void canvasSize(int clientW, int clientH, int& w, int& h) {
    double scaleW = static_cast<double>(maxWidth) / clientW;
    double scaleH = static_cast<double>(maxHeight) / clientH;
    double limit = scaleW < scaleH ? scaleW : scaleH;
    int longest = clientW > clientH ? clientW : clientH;
    double preferred = longest < 480 ? 480.0 / longest : 1.0;
    double scale = preferred < limit ? preferred : limit;
    w = static_cast<int>(clientW * scale + .5);
    h = static_cast<int>(clientH * scale + .5);
    if (w < 1) w = 1;
    if (h < 1) h = 1;
}
} // namespace rain
