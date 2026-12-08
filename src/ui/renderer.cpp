#include "elevate/ui/renderer.hpp"

#include <algorithm>
#include <cstdarg>
#include <cstdio>

#include "elevate/analytics/metrics.hpp"

namespace elevate::ui {

namespace {

std::string format(const char* pattern, ...) {
    char buffer[512];
    va_list args;
    va_start(args, pattern);
    std::vsnprintf(buffer, sizeof buffer, pattern, args);
    va_end(args);
    return buffer;
}

std::string tickText(Tick t) {  // -1 means "has not happened"
    return t < 0 ? std::string("-") : format("t%lld", static_cast<long long>(t));
}

Style styleFor(const Elevator& e) {
    switch (e.state) {
        case ElevatorState::MovingUp: return Style::Up;
        case ElevatorState::MovingDown: return Style::Down;
        case ElevatorState::DoorOpen: return Style::Door;
        case ElevatorState::OutOfService: return Style::Fault;
        default: return Style::Normal;
    }
}

// Car glyph: [^3] up, [v3] down, <3 > doors open, [-3] idle, [XX] broken.
std::string carGlyph(const Elevator& e) {
    const char load = loadSymbol(e.load());
    switch (e.state) {
        case ElevatorState::MovingUp: return format("[^%c]", load);
        case ElevatorState::MovingDown: return format("[v%c]", load);
        case ElevatorState::DoorOpen: return format("<%c >", load);
        case ElevatorState::OutOfService: return "[XX]";
        default: return format("[-%c]", load);
    }
}

// The next floor the car will serve in its current direction.
int targetFloor(const Simulation& sim, const Elevator& e) {
    const FloorMask targets = targetMask(sim, e.id);
    if (targets == 0) return -1;
    const int step = e.direction == Direction::Down ? -1 : 1;
    for (int f = e.floor + (e.betweenFloors() ? step : 0); isFloor(f); f += step) {
        if (targets & floorBit(f)) return f;
    }
    for (int f = e.floor; isFloor(f); f -= step) {
        if (targets & floorBit(f)) return f;
    }
    return -1;
}

std::string floorList(FloorMask mask) {
    std::string out;
    for (int f = 0; f < kFloors; ++f) {
        if (mask & floorBit(f)) out.push_back(floorSymbol(f));
    }
    return out.empty() ? "-" : out;
}

std::string onboardDestinations(const Simulation& sim, const Elevator& e) {
    std::string out;
    for (int slot : e.onboard) out.push_back(floorSymbol(sim.passenger(slot).destination));
    std::sort(out.begin(), out.end());
    return out.empty() ? "-" : out;
}

char heatSymbol(double callsPerTick) {
    if (callsPerTick >= 0.25) return '#';
    if (callsPerTick >= 0.08) return '=';
    if (callsPerTick >= 0.02) return ':';
    if (callsPerTick >= 0.003) return '.';
    return ' ';
}

double carUtilization(const Elevator& e) {
    const long long service = e.idleTicks + e.movingTicks + e.doorOpenTicks;
    return service ? 100.0 * static_cast<double>(e.movingTicks + e.doorOpenTicks) / service : 0.0;
}

void titleBar(Canvas& c, const Simulation& sim, const ViewState& view) {
    c.fillRow(0, ' ', Style::Title);
    const std::string left = format(" ELEVATE %s | %s | %s", view.mode.c_str(),
                                    algorithmName(sim.config().algorithm),
                                    scenarioName(sim.config().scenario));
    const std::string right =
        format("T=%lld %s %d/s ", static_cast<long long>(sim.tick()),
               view.paused ? "PAUSED " : "RUNNING", view.ticksPerSecond);
    c.text(0, 0, left, Style::Title, std::max(0, c.width() - static_cast<int>(right.size()) - 1));
    c.text(c.width() - static_cast<int>(right.size()), 0, right, Style::Title);
}

// Column header plus one row per floor, top floor first. Returns the next row.
int drawBuilding(Canvas& c, const Simulation& sim, int top, int width) {
    const int cars = static_cast<int>(sim.elevators().size());
    const int shaftWidth = cars <= 4 ? 7 : 5;
    const int shaftStart = width - cars * shaftWidth;
    const int queueX = 9;
    const int infoX = shaftStart - 17;
    const int queueWidth = std::max(4, infoX - queueX - 1);

    c.text(0, top, "FLR DEM", Style::Header);
    c.text(queueX, top, "WAITING (destinations)", Style::Header, queueWidth);
    c.text(infoX, top, "WAIT STAY CALL", Style::Header);
    for (const Elevator& e : sim.elevators()) {
        c.text(shaftStart + e.id * shaftWidth, top, format("|E%d", e.id + 1), Style::Header);
    }

    for (int row = 0; row < kFloors; ++row) {
        const int floor = kFloors - 1 - row;
        const int y = top + 1 + row;
        c.text(0, y, floorLabel(floor), Style::Accent);
        const char heat = heatSymbol(sim.predictor().rate(floor));
        c.text(4, y, std::string(3, heat), heat == '#' ? Style::Warn : Style::Dim);

        const auto& queue = sim.queue(floor);
        std::string symbols;
        for (int slot : queue) {
            symbols.push_back(floorSymbol(sim.passenger(slot).destination));
            if (static_cast<int>(symbols.size()) > queueWidth) break;
        }
        if (static_cast<int>(queue.size()) > queueWidth) {
            symbols.resize(queueWidth - 1);
            symbols.push_back('+');
        }
        c.text(queueX, y, symbols, Style::Normal, queueWidth);
        c.text(infoX, y, format("%4d %4d", static_cast<int>(queue.size()), sim.stayingCount(floor)),
               queue.empty() ? Style::Dim : Style::Normal);
        const int assignee = sim.hallAssignee(floor);
        if (assignee >= 0) c.text(infoX + 10, y, format("E%d", assignee + 1), Style::Accent);

        for (const Elevator& e : sim.elevators()) {
            const int x = shaftStart + e.id * shaftWidth;
            c.put(x, y, '|', Style::Dim);
            if (e.floor == floor) {
                c.text(x + 1, y, carGlyph(e), styleFor(e));
            } else if (carCallMask(sim, e.id) & floorBit(floor)) {
                c.text(x + 2, y, "*", Style::Accent);  // requested from inside this car
            } else {
                c.text(x + 2, y, ".", Style::Dim);
            }
        }
    }
    return top + 1 + kFloors;
}

std::string elevatorLine(const Simulation& sim, const Elevator& e) {
    const int target = targetFloor(sim, e);
    return format("E%d %s %-4s %2d/%-2d %3.0f%% to %s use %-6lld dist %-5lld done %-5lld in:%s",
                  e.id + 1, floorLabel(e.floor),
                  e.state == ElevatorState::OutOfService ? "FAIL"
                  : e.state == ElevatorState::DoorOpen   ? "DOOR"
                                                         : toString(e.direction),
                  e.load(), e.capacity, 100.0 * e.load() / e.capacity,
                  target < 0 ? "--" : floorLabel(target), e.totalUsage, e.totalDistance,
                  e.completedTrips, onboardDestinations(sim, e).c_str());
}

std::string lastEventText(const Simulation& sim) {
    if (sim.recentEvents().empty()) return "";
    const Event& e = sim.recentEvents().back();
    std::string text = format("last: t%lld %s", static_cast<long long>(e.tick), toString(e.type));
    if (e.floor >= 0) text += format(" %s", floorLabel(e.floor));
    if (e.car >= 0) text += format(" E%d", e.car + 1);
    return text;
}

void messageAndKeys(Canvas& c, const Simulation& sim, const ViewState& view,
                    const std::string& keys) {
    const int y = c.height() - 2;
    int x = 0;
    if (sim.hasManualIntervention()) {
        c.text(0, y, "[MANUAL]", Style::Warn);
        x = 9;
    }
    if (!teacherDeviations(sim.config()).empty()) {
        c.text(x, y, "[NOT TEACHER RULES]", Style::Warn);
        x += 20;
    }
    c.text(x, y, view.message.empty() ? lastEventText(sim) : view.message,
           view.message.empty() ? Style::Dim : Style::Accent);
    c.text(0, c.height() - 1, keys, Style::Header);
}

void drawDashboard(Canvas& c, const Simulation& sim, int y, int width) {
    const Metrics m = computeMetrics(sim);
    c.text(0, y,
           format("Active %3d/%-3d Waiting %3d Riding %2d Staying %3d Rejected %lld",
                  sim.activeCount(), sim.config().building.populationCap, sim.waitingCount(),
                  sim.ridingCount(), sim.stayingTotal(), m.rejected),
           Style::Normal, width);
    c.text(0, y + 1,
           format("Wait avg %.1f P95 %.0f Max %.0f | total %lld | per person %.1f", m.meanWait,
                  m.p95Wait, m.maxWait, m.totalWaitingTime, m.meanWaitPerPassenger),
           Style::Normal, width);
    c.text(0, y + 2,
           format("Trips %lld Left %lld Thru %.1f/100t Usage %lld Util %.0f%% Starved %lld",
                  m.completedTrips, m.completedPassengers, m.throughput, m.totalUsage,
                  100.0 * m.utilization, m.starvation),
           Style::Normal, width);
}

void buildingPage(Canvas& c, const Simulation& sim, const ViewState& view) {
    const bool wide = c.width() >= 118;
    const int width = wide ? 80 : c.width();
    int y = drawBuilding(c, sim, 1, width);
    for (int x = 0; x < width; ++x) c.put(x, y, '-', Style::Dim);
    ++y;

    const int cars = static_cast<int>(sim.elevators().size());
    const int room = c.height() - y - 5;  // dashboard (3), message, keys
    const int shown = std::min(cars, std::max(3, room));
    for (int i = 0; i < shown; ++i) {
        const Elevator& e = sim.elevator(i);
        c.text(0, y++, elevatorLine(sim, e), styleFor(e), width);
    }
    if (shown < cars) c.text(width - 17, y - 1, " [TAB: all cars]", Style::Accent);
    drawDashboard(c, sim, y, width);

    if (wide) {
        const int px = 82;
        const int pw = c.width() - px;
        c.text(px, 1, "WAITING PEOPLE OVER TIME", Style::Header);
        const auto chart = lineChart(sim.waitingHistory(), pw - 1, 9);
        for (std::size_t i = 0; i < chart.size(); ++i) c.text(px, 2 + static_cast<int>(i), chart[i], Style::Up);
        c.text(px, 13, "CUMULATIVE USAGE", Style::Header);
        long long high = 1;
        for (const Elevator& e : sim.elevators()) high = std::max(high, e.totalUsage);
        for (const Elevator& e : sim.elevators()) {
            const int bar = static_cast<int>((pw - 12) * e.totalUsage / high);
            c.text(px, 14 + e.id, format("E%d ", e.id + 1) + std::string(bar, '#') +
                                      format(" %lld", e.totalUsage), styleFor(e), pw);
        }
    }
    messageAndKeys(c, sim, view,
                   "SPC pause N step +/[ speed 1-9ABC add - del R recall TAB page H help Q menu");
}

void statisticsPage(Canvas& c, const Simulation& sim, const ViewState& view) {
    const Metrics m = computeMetrics(sim);
    const std::vector<std::string> left = {
        format("Total waiting time    %lld", m.totalWaitingTime),
        format("Mean wait / event     %.2f", m.meanWait),
        format("Mean incl. pending    %.2f", m.meanWaitWithPending),
        format("Mean wait / passenger %.2f", m.meanWaitPerPassenger),
        format("Median / P90          %.0f / %.0f", m.medianWait, m.p90Wait),
        format("P95 / P99 / Max       %.0f / %.0f / %.0f", m.p95Wait, m.p99Wait, m.maxWait),
        format("Mean travel time      %.2f", m.meanTravel),
        format("Completed trips       %lld", m.completedTrips),
        format("Passengers left       %lld", m.completedPassengers),
        format("Unfinished requests   %lld", m.unfinishedRequests),
    };
    const std::vector<std::string> right = {
        format("Throughput /100t   %.2f", m.throughput),
        format("Utilization        %.1f%%", 100 * m.utilization),
        format("Load factor        %.1f%%", 100 * m.loadFactor),
        format("Distance / empty   %lld / %lld", m.travelDistance, m.emptyDistance),
        format("Parking distance   %lld", m.repositionDistance),
        format("Door operations    %lld", m.doorOperations),
        format("Usage (energy*)    %lld", m.totalUsage),
        format("Usage imbalance CV %.3f", m.usageImbalance),
        format("Queue mean / max   %.1f / %lld", m.meanQueue, m.maxQueue),
        format("Starved / rejected %lld / %lld", m.starvation, m.rejected),
    };
    c.text(0, 1, "LIVE STATISTICS", Style::Header);
    for (int i = 0; i < 10; ++i) {
        c.text(0, 2 + i, left[i], Style::Normal, 41);
        c.text(42, 2 + i, right[i], Style::Normal, c.width() - 42);
    }

    c.text(0, 12, "WAITING PEOPLE OVER TIME", Style::Header);
    const auto chart = lineChart(sim.waitingHistory(), 44, 7);
    for (std::size_t i = 0; i < chart.size(); ++i) c.text(0, 13 + static_cast<int>(i), chart[i], Style::Up);

    // Distribution of finished waiting times.
    c.text(48, 12, "WAIT DISTRIBUTION (ticks)", Style::Header);
    const int edges[] = {0, 10, 30, 60, 120, 240};
    const auto& counts = sim.stats().waits.counts();
    const double total = std::max<double>(1.0, static_cast<double>(sim.stats().waits.count()));
    for (int b = 0; b < 6; ++b) {
        const std::size_t from = edges[b];
        const std::size_t to = b < 5 ? edges[b + 1] : counts.size();
        std::uint64_t n = 0;
        for (std::size_t v = from; v < std::min(to, counts.size()); ++v) n += counts[v];
        const std::string label =
            b < 5 ? format("%3d-%-3d", edges[b], edges[b + 1] - 1) : std::string("240+   ");
        const int bar = static_cast<int>(18 * static_cast<double>(n) / total + 0.5);
        c.text(48, 13 + b, label + " " + std::string(bar, '#') +
                               format(" %.0f%%", 100.0 * static_cast<double>(n) / total));
    }

    std::string heat = "Demand heat 1F..CF: ";
    for (int f = 0; f < kFloors; ++f) {
        const char h = heatSymbol(sim.predictor().rate(f));
        heat += format("%c%c ", floorSymbol(f), h == ' ' ? '_' : h);
    }
    heat += format(" up %.0f%%", 100.0 * sim.predictor().upShare());
    c.text(0, 20, heat);
    std::string usage = "Usage per car:";
    for (const Elevator& e : sim.elevators()) {
        usage += format(" E%d=%lld(%.0f%%)", e.id + 1, e.totalUsage, carUtilization(e));
    }
    c.text(0, 21, usage);
    messageAndKeys(c, sim, view,
                   "TAB page  SPC pause  N step  X export CSV/JSON  S save  H help  Q menu");
}

void inspectPage(Canvas& c, const Simulation& sim, const ViewState& view) {
    c.text(0, 1, "ELEVATORS", Style::Header);
    int y = 2;
    for (const Elevator& e : sim.elevators()) {
        c.text(0, y++,
               format("E%d %s %-14s %s %d/%d  idle %lld door %lld empty %lld calls:%s queue:%s",
                      e.id + 1, floorLabel(e.floor), toString(e.state), toString(e.direction),
                      e.load(), e.capacity, e.idleTicks, e.doorOpenTicks, e.emptyDistance,
                      floorList(carCallMask(sim, e.id)).c_str(),
                      floorList(targetMask(sim, e.id)).c_str()),
               styleFor(e));
    }
    ++y;
    const auto slots = sim.activeSlots();
    c.text(0, y++, format("PASSENGER (UP/DOWN to browse %d)", static_cast<int>(slots.size())),
           Style::Header);
    if (!slots.empty()) {
        const int n = static_cast<int>(slots.size());
        const Passenger& p = sim.passenger(slots[((view.inspectIndex % n) + n) % n]);
        const std::string lines[] = {
            format("id %llu  state %s", static_cast<unsigned long long>(p.id), toString(p.state)),
            format("floor %s  destination %s", floorLabel(p.floor), floorLabel(p.destination)),
            format("arrived t%lld  waiting since t%lld  boarded %s",
                   static_cast<long long>(p.arrivalTick), static_cast<long long>(p.waitStartTick),
                   tickText(p.boardingTick).c_str()),
            format("reached destination %s  remaining stay %lld",
                   tickText(p.destinationArrivalTick).c_str(),
                   static_cast<long long>(p.remainingStayTime(sim.tick()))),
            format("total wait %lld  total travel %lld  trips %d  elevator %s",
                   static_cast<long long>(p.totalWaitingTime),
                   static_cast<long long>(p.totalTravelTime), p.completedTrips,
                   p.elevator < 0 ? "-" : format("E%d", p.elevator + 1).c_str()),
        };
        for (const std::string& line : lines) c.text(0, y++, line);
    }
    messageAndKeys(c, sim, view,
                   "UP/DOWN passenger  TAB page  E fail/recover  SPC pause  N step  Q menu");
}

// Folded view for terminals smaller than 80x24.
void smallPage(Canvas& c, const Simulation& sim) {
    const int cars = static_cast<int>(sim.elevators().size());
    if (c.width() < 24 + cars * 5 || c.height() < 16) {
        c.text(0, 0, "Terminal too small", Style::Warn);
        c.text(0, 1, format("need %dx%d", kMinWidth, kMinHeight));
        c.text(0, 2, format("now %dx%d", c.width(), c.height()));
        c.text(0, 3, "Q returns to menu", Style::Dim);
        return;
    }
    c.text(0, 0, format("T=%lld compact (enlarge to %dx%d)", static_cast<long long>(sim.tick()),
                        kMinWidth, kMinHeight), Style::Title);
    c.text(0, 1, "FLR WAIT STAY", Style::Header);
    for (int row = 0; row < kFloors; ++row) {
        const int floor = kFloors - 1 - row;
        c.text(0, 2 + row, format("%s  %4d %4d", floorLabel(floor),
                                  static_cast<int>(sim.queue(floor).size()),
                                  sim.stayingCount(floor)));
        for (const Elevator& e : sim.elevators()) {
            c.text(15 + e.id * 5, 2 + row, e.floor == floor ? carGlyph(e) : std::string(" .  "),
                   e.floor == floor ? styleFor(e) : Style::Dim);
        }
    }
    c.text(0, 2 + kFloors, format("Active %d Waiting %d Trips %lld", sim.activeCount(),
                                  sim.waitingCount(), sim.stats().completedTrips));
    c.text(0, 3 + kFloors, "SPC N Q H", Style::Header);
}

}  // namespace

std::vector<std::string> lineChart(const std::deque<int>& values, int width, int height) {
    std::vector<std::string> rows;
    if (width < 8 || height < 2) return rows;
    // The whole history is shown: when it is longer than the plot, each column
    // is the average of a bucket of consecutive samples.
    const int total = static_cast<int>(values.size());
    const int columns = std::min(width - 5, total);
    std::vector<int> points;
    for (int c = 0; c < columns; ++c) {
        const int from = c * total / columns;
        const int to = (c + 1) * total / columns;
        long long sum = 0;
        for (int i = from; i < to; ++i) sum += values[i];
        points.push_back(static_cast<int>((sum + (to - from) / 2) / (to - from)));
    }
    int high = 1;
    for (int v : points) high = std::max(high, v);
    for (int r = 0; r < height; ++r) {
        const int level = height - r;  // height (top) .. 1 (bottom)
        std::string line = r == 0 ? format("%4d|", high) : (r == height - 1 ? "   0|" : "    |");
        for (int v : points) {
            // One mark per column, on the row that covers its value.
            const int mine = std::max(1, (v * height + high - 1) / high);
            line.push_back(mine == level ? '*' : ' ');
        }
        rows.push_back(line);
    }
    return rows;
}

std::vector<std::string> helpLines() {
    return {
        "SIMULATION KEYS",
        "  1-9 A B C   add one person on 1F-9F, AF, BF, CF",
        "  -           remove one person (newest waiting first)",
        "  R           move every elevator to 1F instantly",
        "  SPACE       pause / resume          N   single tick",
        "  + or ]      faster                  [   slower",
        "  M           next dispatch algorithm     (not in Classic Mode)",
        "  F           next traffic scenario       (not in Classic Mode)",
        "  E then 1-8  fail / recover an elevator  (not in Classic Mode)",
        "  TAB         next page               I   inspect passengers / elevators",
        "  S / L       save / load elevate.sav     X  export CSV and JSON",
        "  H           this help                   Q  back to menu",
        "SYMBOLS",
        "  [^3] up  [v3] down  <3 > doors open  [-3] idle  [XX] out of service",
        "  digit = riders (A = 10)   * = floor requested inside that car",
        "  DEM = recent demand: . : = #     CALL = elevator assigned to the floor",
        "  Waiting people are shown by their destination floor.",
        "Speed and pause only change the display, never the simulation result.",
    };
}

void renderSimulation(Canvas& canvas, const Simulation& sim, const ViewState& view) {
    canvas.clear();
    if (view.page == Page::Help) {
        renderText(canvas, "HELP", helpLines(), 0, "press any key to return");
        return;
    }
    if (canvas.width() < kMinWidth || canvas.height() < kMinHeight) {
        smallPage(canvas, sim);
        return;
    }
    titleBar(canvas, sim, view);
    if (view.page == Page::Building) buildingPage(canvas, sim, view);
    if (view.page == Page::Statistics) statisticsPage(canvas, sim, view);
    if (view.page == Page::Inspect) inspectPage(canvas, sim, view);
}

void renderMenu(Canvas& canvas, const std::string& title, const std::vector<std::string>& items,
                int selected, const std::vector<std::string>& notes) {
    canvas.clear();
    canvas.fillRow(0, ' ', Style::Title);
    canvas.text(1, 0, title, Style::Title);
    const int visible = std::max(1, canvas.height() - 4 - static_cast<int>(notes.size()));
    const int first = std::max(0, std::min(selected - visible / 2,
                                           static_cast<int>(items.size()) - visible));
    for (int i = first; i < static_cast<int>(items.size()) && i - first < visible; ++i) {
        const bool current = i == selected;
        canvas.text(2, 2 + i - first, (current ? "> " : "  ") + items[i],
                    current ? Style::Selected : Style::Normal);
    }
    int y = canvas.height() - static_cast<int>(notes.size()) - 1;
    for (const std::string& note : notes) canvas.text(2, y++, note, Style::Dim);
}

void renderText(Canvas& canvas, const std::string& title, const std::vector<std::string>& lines,
                int firstLine, const std::string& footer) {
    canvas.clear();
    canvas.fillRow(0, ' ', Style::Title);
    canvas.text(1, 0, title, Style::Title);
    for (int y = 2; y < canvas.height() - 2; ++y) {
        const int i = firstLine + y - 2;
        if (i >= 0 && i < static_cast<int>(lines.size())) canvas.text(1, y, lines[i]);
    }
    canvas.text(1, canvas.height() - 1, footer, Style::Header);
}

}  // namespace elevate::ui
