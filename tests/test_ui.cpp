// Screens and keyboard handling without a terminal.
#include <cstdio>

#include "elevate/analytics/metrics.hpp"
#include "elevate/ui/renderer.hpp"
#include "elevate/ui/session.hpp"
#include "test_framework.hpp"
#include "test_helpers.hpp"

using namespace elevate;
using namespace elevate::ui;

namespace {

std::string screenOf(const Simulation& sim, int width, int height, Page page = Page::Building) {
    Canvas canvas(width, height);
    ViewState view;
    view.page = page;
    renderSimulation(canvas, sim, view);
    return canvas.toString();
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

Session makeSession(SessionMode mode, std::uint64_t seed = 3) {
    return Session(std::make_unique<Simulation>(classicConfig(seed)), mode,
                   "elevate_test_session.sav");
}

}  // namespace

TEST(ui, building_screen_fits_80x24_and_shows_every_floor) {
    Simulation sim(classicConfig(4));
    sim.run(400);
    const std::string screen = screenOf(sim, 80, 24);
    for (int f = 0; f < kFloors; ++f) CHECK(contains(screen, std::string("\n") + floorLabel(f)));
    for (const char* part : {"CLASSIC", "Teacher Baseline", "|E1", "|E2", "|E3", "E1 ", "E2 ",
                             "E3 ", "Active", "Wait avg", "per person", "Usage", "T=400",
                             "Q menu"}) {
        CHECK(contains(screen, part));
    }
    CHECK(!contains(screen, "too small"));
}

TEST(ui, riders_and_waiting_destinations_are_drawn) {
    SimulationConfig c = helpers::quiet();
    c.building.elevators = 1;
    Simulation sim(c);
    for (int i = 0; i < 12; ++i) sim.injectPassenger(kLobby, 11);
    sim.run(2);
    const std::string screen = screenOf(sim, 80, 24);
    CHECK(contains(screen, "<A >"));       // ten riders shown as A, doors open
    CHECK(contains(screen, "CC "));        // two people still waiting for CF
    CHECK(contains(screen, "in:CCCCCCCCCC"));
    sim.failElevator(0);
    CHECK(contains(screenOf(sim, 80, 24), "[XX]"));
}

TEST(ui, every_page_renders_at_many_sizes) {
    SimulationConfig c = classicConfig(5);
    c.building.elevators = 8;
    c.building.capacity = 30;
    Simulation sim(c);
    sim.run(800);
    for (Page page : {Page::Building, Page::Statistics, Page::Inspect, Page::Help}) {
        for (int width : {1, 10, 40, 64, 80, 100, 120, 200}) {
            for (int height : {1, 5, 16, 24, 40, 60}) {
                CHECK_EQ(screenOf(sim, width, height, page).empty(), false);
            }
        }
    }
    CHECK(contains(screenOf(sim, 80, 24), "|E8"));
    CHECK(contains(screenOf(sim, 80, 24), "TAB: all cars"));
    CHECK(contains(screenOf(sim, 80, 30, Page::Inspect), "E8 "));
}

TEST(ui, small_terminals_get_a_folded_view_or_a_message) {
    Simulation sim(classicConfig(5));
    CHECK(contains(screenOf(sim, 60, 20), "compact"));
    CHECK(contains(screenOf(sim, 30, 10), "too small"));
    CHECK(contains(screenOf(sim, 130, 30), "WAITING PEOPLE OVER TIME"));
}

TEST(ui, rendering_does_not_change_the_simulation) {
    Simulation watched(classicConfig(9));
    Simulation headless(classicConfig(9));
    for (int t = 0; t < 300; ++t) {
        watched.step();
        screenOf(watched, 100, 30);
        screenOf(watched, 80, 24, Page::Statistics);
    }
    headless.run(300);
    CHECK_EQ(watched.stateHash(), headless.stateHash());
}

TEST(ui, classic_mode_accepts_assignment_keys_only) {
    Session s = makeSession(SessionMode::Classic);
    s.handleKey('5');
    CHECK_EQ(s.simulation().queue(4).size(), static_cast<std::size_t>(1));
    s.handleKey('C');
    s.handleKey('a');
    CHECK_EQ(s.simulation().queue(11).size(), static_cast<std::size_t>(1));
    CHECK_EQ(s.simulation().queue(9).size(), static_cast<std::size_t>(1));
    s.handleKey('-');
    CHECK_EQ(s.simulation().activeCount(), 2);
    s.handleKey('r');
    CHECK_EQ(s.simulation().stats().removed, 1);
    const std::size_t actions = s.simulation().interventions().size();
    s.handleKey('m');
    s.handleKey('f');
    s.handleKey('e');
    CHECK_EQ(s.simulation().interventions().size(), actions);
    CHECK(s.simulation().config().algorithm == AlgorithmId::Teacher);
    CHECK(contains(s.view().message, "Classic"));
    CHECK(!s.handleKey('q'));
}

TEST(ui, advanced_keys_switch_algorithm_scenario_and_failures) {
    Session s = makeSession(SessionMode::Advanced);
    s.handleKey('m');
    CHECK(s.simulation().config().algorithm == AlgorithmId::Fcfs);
    s.handleKey('f');
    CHECK(s.simulation().config().scenario == ScenarioId::MorningRush);
    s.handleKey('e');
    s.handleKey('2');  // goes to the elevator prompt, not "add a person on 2F"
    CHECK(!s.simulation().elevator(1).inService());
    CHECK_EQ(s.simulation().activeCount(), 0);
    s.handleKey('e');
    s.handleKey('2');
    CHECK(s.simulation().elevator(1).inService());
    s.handleKey('e');
    s.handleKey('9');
    CHECK(contains(s.view().message, "no such elevator"));
}

TEST(ui, inspect_and_tab_keys_switch_pages) {
    Session s = makeSession(SessionMode::Classic);
    s.handleKey('i');
    CHECK(s.view().page == Page::Inspect);
    s.handleKey('i');
    CHECK(s.view().page == Page::Building);
    s.handleKey('	');
    CHECK(s.view().page == Page::Statistics);
    s.handleKey('h');
    CHECK(s.view().page == Page::Help);
    s.handleKey('q');  // any key leaves the help page, it does not quit
    CHECK(s.view().page == Page::Building);
}

TEST(ui, pause_step_and_speed_do_not_change_results) {
    Session slow = makeSession(SessionMode::Classic);
    Session fast = makeSession(SessionMode::Classic);
    for (int i = 0; i < 10; ++i) fast.handleKey('+');
    CHECK_EQ(fast.view().ticksPerSecond, 500);
    for (int i = 0; i < 10; ++i) slow.handleKey('[');
    CHECK_EQ(slow.view().ticksPerSecond, 1);
    while (fast.simulation().tick() < 200) fast.advance(0.02);
    slow.handleKey(' ');
    slow.advance(10.0);
    CHECK_EQ(slow.simulation().tick(), 0);  // paused
    while (slow.simulation().tick() < fast.simulation().tick()) slow.handleKey('n');
    CHECK_EQ(slow.simulation().stateHash(), fast.simulation().stateHash());
}

TEST(ui, save_and_load_keys) {
    Session s = makeSession(SessionMode::Classic);
    for (int i = 0; i < 50; ++i) s.handleKey('n');
    s.handleKey('s');
    CHECK(contains(s.view().message, "saved"));
    const std::uint64_t saved = s.simulation().stateHash();
    for (int i = 0; i < 50; ++i) s.handleKey('n');
    CHECK(s.simulation().stateHash() != saved);
    s.handleKey('l');
    CHECK(contains(s.view().message, "loaded"));
    CHECK_EQ(s.simulation().stateHash(), saved);
    CHECK(s.view().paused);
    std::remove("elevate_test_session.sav");
}

TEST(ui, line_chart_scales_to_the_maximum) {
    const std::deque<int> values{0, 5, 10};
    const auto chart = lineChart(values, 10, 2);
    CHECK_EQ(chart.size(), static_cast<std::size_t>(2));
    CHECK_EQ(chart[0], std::string("  10|  *"));
    CHECK_EQ(chart[1], std::string("   0|** "));
    CHECK(lineChart(values, 4, 2).empty());
}
