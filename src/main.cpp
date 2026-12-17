#include <Geode/Geode.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
#include <Geode/utils/file.hpp>
#include <Geode/utils/async.hpp>
#include <ctime>

using namespace geode::prelude;

// Center-crop to a square, resize, and save as PNG
template <class Path>
static bool saveScaled(CCImage& src, int size, Path const& out) {
    int w = src.getWidth(), h = src.getHeight();
    int side = std::min(w, h), bpp = src.hasAlpha() ? 4 : 3;
    int ox = (w - side) / 2, oy = (h - side) / 2;
    auto in = src.getData();
    std::vector<unsigned char> px(size * size * 4);

    for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) {
        // average the source area (alpha is premultiplied)
        int x0 = ox + x * side / size, x1 = std::max(x0 + 1, ox + (x + 1) * side / size);
        int y0 = oy + y * side / size, y1 = std::max(y0 + 1, oy + (y + 1) * side / size);
        unsigned long long sum[4] = {}, n = 0;
        for (int sy = y0; sy < y1; sy++) for (int sx = x0; sx < x1; sx++, n++) {
            auto p = in + (sy * w + sx) * bpp;
            for (int c = 0; c < 3; c++) sum[c] += p[c];
            sum[3] += bpp == 4 ? p[3] : 255;
        }
        auto d = &px[(y * size + x) * 4];
        unsigned a = sum[3] / n;
        for (int c = 0; c < 3; c++)
            d[c] = a ? std::min<unsigned>(255, sum[c] / n * 255 / a) : 0;
        d[3] = a;
    }

    CCImage img;
    if (!img.initWithImageData(px.data(), px.size(), CCImage::kFmtRawData, size, size, 8)) return false;
    return img.saveToFile(utils::string::pathToString(out).c_str(), false);
}

// Solid white outline (glow) or a fully transparent layer
template <class Path>
static bool saveLayer(int size, int border, Path const& out) {
    std::vector<unsigned char> px(size * size * 4, 0);
    for (int y = 0; y < size; y++) for (int x = 0; x < size; x++)
        if (x < border || y < border || x >= size - border || y >= size - border)
            std::fill_n(&px[(y * size + x) * 4], 4, 255);
    CCImage img;
    if (!img.initWithImageData(px.data(), px.size(), CCImage::kFmtRawData, size, size, 8)) return false;
    return img.saveToFile(utils::string::pathToString(out).c_str(), false);
}

template <class Path>
static bool makeCube(Path const& picture) {
    auto data = file::readBinary(picture);
    if (!data) return false;
    auto bytes = std::move(data).unwrap();
    if (bytes.size() < 4) return false;

    bool png = bytes[0] == 0x89 && bytes[1] == 'P';
    bool jpg = bytes[0] == 0xFF && bytes[1] == 0xD8;
    if (!png && !jpg) return false;

    CCImage src;
    if (!src.initWithImageData(bytes.data(), bytes.size(), png ? CCImage::kFmtPng : CCImage::kFmtJpg)) return false;

    auto name = fmt::format("easyicon{}", std::time(nullptr));
    auto dir = dirs::getModConfigDir() / "hiimjustin000.more_icons" / "icon" / name;
    if (!file::createDirectoryAll(dir)) return false;

    for (auto [suffix, k] : { std::pair{"", 1}, {"-hd", 2}, {"-uhd", 4} }) {
        auto path = [&](char const* part) { return dir / fmt::format("{}{}_001{}.png", name, part, suffix); };
        if (!saveScaled(src, 30 * k, path(""))) return false;
        if (!saveLayer(30 * k, 0, path("_2"))) return false;
        if (!saveLayer(32 * k, k, path("_glow"))) return false;
    }
    return true;
}

class $modify(EasyIconGarageLayer, GJGarageLayer) {
    struct Fields {
        async::TaskHolder<file::PickResult> pick;
    };

    bool init() {
        if (!GJGarageLayer::init()) return false;

        auto sprite = CCSprite::createWithSpriteFrameName("GJ_plusBtn_001.png");
        sprite->setScale(.7f);
        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(EasyIconGarageLayer::onAddPicture));
        button->setID("add-picture-button"_spr);

        auto menu = CCMenu::create();
        menu->setID("easyicon-menu"_spr);
        auto win = CCDirector::get()->getWinSize();
        menu->setPosition({ win.width - 30.f, 30.f });
        menu->addChild(button);
        this->addChild(menu, 10);
        return true;
    }

    void onAddPicture(CCObject*) {
        file::FilePickOptions options;
        options.filters = { { "Pictures", { "*.png", "*.jpg", "*.jpeg" } } };
        m_fields->pick.spawn(file::pick(file::PickMode::OpenFile, options), [](file::PickResult result) {
            if (!result) return;
            auto picked = std::move(result).unwrap();
            if (!picked) return;
            bool ok = makeCube(*picked);
            FLAlertLayer::create(
                "EasyIcon",
                ok ? "Cube added! <cy>Restart the game</c> to see it in More Icons."
                   : "Couldn't make a cube from this file. Use a PNG or JPG.",
                "OK"
            )->show();
        });
    }
};
