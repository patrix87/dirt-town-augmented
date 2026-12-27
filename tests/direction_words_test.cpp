// direction_words_test.cpp - the unit tests of a mirror's turn and the camera offset in words.
#include <string>
#include "common/direction_words.h"
#include "common/geometry.h"
#include "common/texts.h"
#include "test.h"

namespace {

// Another order in each text than in English, as a translation may have.
dtvr::Texts words() {
    dtvr::Texts texts;
    texts.read("degrees_left = {degrees}° left\ndegrees_right = {degrees}° right\ndegrees_up = {degrees}° up\n"
               "degrees_down = down {degrees}°\ndegrees_none = 0°\nmetres_left = {metres} m left\n"
               "metres_right = {metres} m right\nmetres_up = {metres} m up\nmetres_down = {metres} m down\n"
               "metres_ahead = {metres} m ahead\nmetres_back = {metres} m back\nmetres_none = 0 m\n");
    return texts;
}

}  // namespace

TEST(a_mirrors_turn_names_each_direction_and_never_has_a_minus_sign) {
    const dtvr::Texts texts = words();
    const std::string leftAndDown = dtvr::turnWords(texts, -11.0, -2.0);
    const std::string rightAndUp = dtvr::turnWords(texts, 11.4, 1.6);
    CHECK(leftAndDown == "11° left, down 2°");
    CHECK(rightAndUp == "11° right, 2° up");
}

TEST(a_direction_that_rounds_to_nothing_is_left_out) {
    const dtvr::Texts texts = words();
    const std::string raised = dtvr::turnWords(texts, -0.4, 3.0);
    const std::string left = dtvr::turnWords(texts, -7.0, 0.3);
    const std::string nothing = dtvr::turnWords(texts, -0.4, -0.2);
    CHECK(raised == "3° up");
    CHECK(left == "7° left");
    CHECK(nothing == "0°");
    CHECK(dtvr::turnWords(texts, 0.0, 0.0) == "0°");
}

TEST(the_camera_offset_is_told_the_same_way_in_metres) {
    const dtvr::Texts texts = words();
    const std::string three = dtvr::offsetWords(texts, {0.1, -0.052, -0.3});
    const std::string two = dtvr::offsetWords(texts, {-0.25, 0.004, 0.02});
    const std::string none = dtvr::offsetWords(texts, {-0.001, 0.0, 0.0});
    CHECK(three == "0.10 m right, 0.05 m down, 0.30 m ahead");
    CHECK(two == "0.25 m left, 0.02 m back");
    CHECK(none == "0 m");
}
