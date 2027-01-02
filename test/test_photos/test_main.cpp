// Ricerca, decodifica e ingrandimento delle foto, con i file di test/data.
// Le foto di prova hanno un colore per quadrante: rosso, verde, blu e bianco.

#include <unity.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "PhotoDecoder.h"
#include "PhotoList.h"
#include "PhotoStore.h"
#include "PhotoView.h"

namespace {
const std::atomic<bool> kGoOn{false};

std::string file(const char* name) { return std::string("test/data/photos/") + name; }

char colorName(uint16_t color) {
    const int red = color >> 11;
    const int green = color >> 6 & 31;
    const int blue = color & 31;
    if (red > 24 && green > 24 && blue > 24) return 'W';
    if (red > 24 && green < 8 && blue < 8) return 'R';
    if (green > 24 && red < 8 && blue < 8) return 'G';
    if (blue > 24 && red < 8 && green < 8) return 'B';
    return color == 0 ? '.' : '?';
}

/// Colori dei quattro quadranti, da sinistra a destra e dall'alto in basso.
std::string quadrants(const uint16_t* pixels, int width, int height) {
    std::string colors;
    for (const int y : {height / 4, height * 3 / 4}) {
        for (const int x : {width / 4, width * 3 / 4}) colors += colorName(pixels[y * width + x]);
    }
    return colors;
}

void expectPhoto(const char* name, int width, int height) {
    Photo photo;
    const PhotoError error = decodePhoto(file(name).c_str(), photo, kGoOn);
    TEST_ASSERT_EQUAL_MESSAGE(static_cast<int>(PhotoError::None), static_cast<int>(error), name);
    TEST_ASSERT_EQUAL_MESSAGE(width, photo.width(), name);
    TEST_ASSERT_EQUAL_MESSAGE(height, photo.height(), name);
    for (const Photo::Level& level : photo.levels) {
        const std::string colors = quadrants(level.pixels.get(), level.width, level.height);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("RGBW", colors.c_str(), name);
        // Anche l'ultimo pixel è stato scritto.
        const uint16_t last = level.pixels[static_cast<size_t>(level.width) * level.height - 1];
        TEST_ASSERT_EQUAL_MESSAGE('W', colorName(last), name);
    }
}

void expectError(const std::string& path, PhotoError expected) {
    Photo photo;
    TEST_ASSERT_EQUAL_MESSAGE(static_cast<int>(expected),
                              static_cast<int>(decodePhoto(path.c_str(), photo, kGoOn)),
                              path.c_str());
    TEST_ASSERT_EQUAL(0, photo.width());
}
}  // namespace

void setUp() {}
void tearDown() {}

void test_every_camera_orientation_is_straightened() {
    for (int orientation = 1; orientation <= 8; ++orientation) {
        expectPhoto(("orientation-" + std::to_string(orientation) + ".jpg").c_str(), 96, 64);
    }
}

void test_large_photos_are_reduced() {
    expectPhoto("large.jpg", 1500, 1000);
    expectPhoto("huge.jpg", 1000, 750);
    expectPhoto("wide.png", 2000, 600);
}

void test_progressive_photos_open_at_low_resolution() { expectPhoto("progressive.jpg", 200, 150); }

void test_png_variants() {
    expectPhoto("palette.png", 96, 64);
    expectPhoto("alpha.png", 96, 64);
    expectError(file("interlaced.png"), PhotoError::Unsupported);
}

void test_bad_files_are_reported() {
    expectError(file("missing.jpg"), PhotoError::Unreadable);
    expectError("platformio.ini", PhotoError::Unsupported);

    // Una foto troncata non deve bloccare né uscire dalla memoria.
    std::vector<char> data(20000);
    std::FILE* source = std::fopen(file("large.jpg").c_str(), "rb");
    TEST_ASSERT_NOT_NULL(source);
    data.resize(std::fread(data.data(), 1, data.size(), source));
    std::fclose(source);
    const char* path = ".pio/build/native/truncated.jpg";
    for (const size_t length : {size_t{3}, size_t{100}, size_t{700}, data.size()}) {
        std::FILE* cut = std::fopen(path, "wb");
        TEST_ASSERT_NOT_NULL(cut);
        std::fwrite(data.data(), 1, length, cut);
        std::fclose(cut);
        Photo photo;
        decodePhoto(path, photo, kGoOn);
    }
    std::remove(path);
}

void test_decoding_can_be_cancelled() {
    const std::atomic<bool> stop{true};
    for (const char* name : {"large.jpg", "wide.png"}) {
        Photo photo;
        TEST_ASSERT_EQUAL(static_cast<int>(PhotoError::Cancelled),
                          static_cast<int>(decodePhoto(file(name).c_str(), photo, stop)));
        TEST_ASSERT_EQUAL(0, photo.width());
    }
}

void test_list_finds_photos_in_subfolders() {
    PhotoList list;
    TEST_ASSERT_TRUE(list.scan("test/data/sd", kGoOn));
    TEST_ASSERT_EQUAL(3, list.size());
    for (size_t i = 0; i < list.size(); ++i) {
        if (std::string(list.name(i)) == "IMG_0001.jpg") {
            TEST_ASSERT_EQUAL_STRING("test/data/sd/DCIM/IMG_0001.jpg", list.path(i));
        }
    }
    TEST_ASSERT_FALSE(list.scan("test/data/missing", kGoOn));
    TEST_ASSERT_EQUAL(0, list.size());
}

void test_list_starts_from_the_most_recent() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "pcdeck-test-dates";
    fs::remove_all(folder);
    fs::create_directories(folder / "Fotocamera");
    // Le date dei file valgono solo per quelli senza una data nel nome.
    const auto now = fs::file_time_type::clock::now();
    const auto add = [&](const char* name, int daysAgo) {
        std::ofstream(folder / name) << "x";
        fs::last_write_time(folder / name, now - std::chrono::hours(24 * daysAgo));
    };
    add("vecchia.jpg", 20000);
    add("Fotocamera/2020-01-02 10.30.05.jpg", 1);
    add("Fotocamera/2020-01-02 10.30.04.jpg", 0);
    add("IMG_20200102_103006.jpg", 2);
    add("IMG-20200103-WA0001.jpg", 3);
    add("ieri.png", 1);
    add("12345678901234.jpg", 2);  // Non è una data.
    add("20201399.jpg", 3);        // Nemmeno questa.

    PhotoList list;
    TEST_ASSERT_TRUE(list.scan(folder.string().c_str(), kGoOn));
    const char* const expected[] = {"ieri.png",
                                    "12345678901234.jpg",
                                    "20201399.jpg",
                                    "IMG-20200103-WA0001.jpg",
                                    "IMG_20200102_103006.jpg",
                                    "2020-01-02 10.30.05.jpg",
                                    "2020-01-02 10.30.04.jpg",
                                    "vecchia.jpg"};
    TEST_ASSERT_EQUAL(std::size(expected), list.size());
    for (size_t i = 0; i < list.size(); ++i) {
        TEST_ASSERT_EQUAL_STRING(expected[i], list.name(i));
    }
    list.remove(1);
    TEST_ASSERT_EQUAL(std::size(expected) - 1, list.size());
    TEST_ASSERT_EQUAL_STRING("20201399.jpg", list.name(1));
    fs::remove_all(folder);
}

void test_view_fits_zooms_and_stays_inside() {
    Photo photo;
    decodePhoto(file("large.jpg").c_str(), photo, kGoOn);
    constexpr int kWidth = 240, kHeight = 280;
    std::vector<uint16_t> out(kWidth * kHeight);
    PhotoView view;
    view.setViewport(kWidth, kHeight);
    view.setPhoto(photo.width(), photo.height());

    // Intera: 240x160 al centro, con bande nere sopra e sotto.
    view.draw(photo, out.data());
    TEST_ASSERT_FALSE(view.zoomed());
    TEST_ASSERT_EQUAL('.', colorName(out[30 * kWidth + 60]));
    TEST_ASSERT_EQUAL('R', colorName(out[100 * kWidth + 60]));
    TEST_ASSERT_EQUAL('G', colorName(out[100 * kWidth + 239]));
    TEST_ASSERT_EQUAL('B', colorName(out[180 * kWidth]));
    TEST_ASSERT_EQUAL('W', colorName(out[180 * kWidth + 180]));

    // Il punto sotto il dito resta fermo.
    view.zoomBy(3, 60, 100);
    TEST_ASSERT_TRUE(view.zoomed());
    view.draw(photo, out.data());
    TEST_ASSERT_EQUAL_STRING("RRRR", quadrants(out.data(), kWidth, kHeight).c_str());

    // Trascinata oltre il bordo, si ferma all'angolo in basso a destra.
    view.moveBy(-5000, -5000);
    view.draw(photo, out.data());
    TEST_ASSERT_EQUAL_STRING("WWWW", quadrants(out.data(), kWidth, kHeight).c_str());
    TEST_ASSERT_EQUAL('W', colorName(out.back()));

    view.zoomBy(1000, 120, 140);
    TEST_ASSERT_TRUE(view.zoom() <= 2.0F);
    view.draw(photo, out.data());
    view.zoomBy(0.0001F, 0, 0);
    TEST_ASSERT_FALSE(view.zoomed());

    // Trascinata di lato per cambiare foto.
    for (const int shift : {-100, 100, -240, 240, 900}) view.draw(photo, out.data(), shift);
    view.draw(photo, out.data(), 120);
    TEST_ASSERT_EQUAL('.', colorName(out[100 * kWidth + 60]));
    TEST_ASSERT_EQUAL('R', colorName(out[100 * kWidth + 180]));
}

std::string contents(const std::string& path) {
    std::string data;
    std::FILE* opened = std::fopen(path.c_str(), "rb");
    TEST_ASSERT_NOT_NULL_MESSAGE(opened, path.c_str());
    for (int c = std::fgetc(opened); c != EOF; c = std::fgetc(opened)) data += static_cast<char>(c);
    std::fclose(opened);
    return data;
}

void test_saves_photos_without_overwriting() {
    const auto root = std::filesystem::temp_directory_path() / "pcdeck-test-foto";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root);
    const std::string base = root.string();
    const auto save = [&](const char* name, const std::string& data) {
        return savePhoto(base.c_str(), name, reinterpret_cast<const uint8_t*>(data.data()),
                         data.size());
    };
    const std::string large(100000, 'a');
    TEST_ASSERT_EQUAL_STRING("2027-01-01 10.00.00.jpg", save("2027-01-01 10.00.00", large).c_str());
    TEST_ASSERT_EQUAL_STRING("2027-01-01 10.00.00 (2).jpg",
                             save("2027-01-01 10.00.00", "b").c_str());
    TEST_ASSERT_TRUE(large == contents(base + "/Fotocamera/2027-01-01 10.00.00.jpg"));
    TEST_ASSERT_TRUE("b" == contents(base + "/Fotocamera/2027-01-01 10.00.00 (2).jpg"));
    // Un nome non può uscire dalla cartella.
    TEST_ASSERT_EQUAL_STRING("_.._x_y.jpg", save("/../x\\y", "c").c_str());
    TEST_ASSERT_EQUAL_STRING("foto.jpg", save("", "d").c_str());
    int files = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
        files += entry.is_regular_file();
    }
    TEST_ASSERT_EQUAL(4, files);  // Nessun file provvisorio.
    std::filesystem::remove_all(root);
    TEST_ASSERT_EQUAL_STRING("", save("senza scheda", "e").c_str());
}

void test_decodes_from_memory() {
    const std::string data = contents("test/data/sd/DCIM/IMG_0001.jpg");
    Photo photo;
    const auto* bytes = reinterpret_cast<const uint8_t*>(data.data());
    TEST_ASSERT_TRUE(decodePhoto(bytes, data.size(), photo) == PhotoError::None);
    TEST_ASSERT_GREATER_THAN(0, photo.width());
    TEST_ASSERT_TRUE(decodePhoto(bytes, 20, photo) != PhotoError::None);
    TEST_ASSERT_EQUAL(0, photo.width());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_every_camera_orientation_is_straightened);
    RUN_TEST(test_large_photos_are_reduced);
    RUN_TEST(test_progressive_photos_open_at_low_resolution);
    RUN_TEST(test_png_variants);
    RUN_TEST(test_bad_files_are_reported);
    RUN_TEST(test_decoding_can_be_cancelled);
    RUN_TEST(test_list_finds_photos_in_subfolders);
    RUN_TEST(test_list_starts_from_the_most_recent);
    RUN_TEST(test_view_fits_zooms_and_stays_inside);
    RUN_TEST(test_saves_photos_without_overwriting);
    RUN_TEST(test_decodes_from_memory);
    return UNITY_END();
}
