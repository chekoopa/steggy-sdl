#pragma once
#include "egg_feeder.h"
#include "egg_flight.h"
#include "egg_resolution.h"
#include "slingshot.h"
#include <cstdint>

// Raw byte conditions from 0x404980; ==1 differs from nonzero for the
// input/aim-only gates. Pause and application focus belong to the caller.
struct EndlessShotGates {
    std::uint8_t inputBlocked580 = 0, aimOnly128 = 0;
    int countdown336 = 0;
    bool dialog340 = false;
    std::uint8_t lost304 = 0, gameOver305 = 0, chargeFlash2724 = 0;
};
struct EndlessShotRequest {
    bool accepted = false;
    std::optional<std::uint64_t> flightId;
};
struct EndlessFlyingEgg {
    EggFlight egg;
    bool foreground = true;
    std::uint64_t id;
    float spark = 0;
};
struct EndlessImpact {
    std::uint64_t id;
    unsigned type, bonus;
    EggFlight::State state;
    EggCellPosition cell;
    EggResolution resolution;
    std::optional<int> recoilY; // Native blast tail sets -50, even with no hit.
    int worldX = 0, worldY = 0;
};

// Common shot/feeder mechanics used by Endless. This owns no score, particles,
// bonuses, audio, grid clock or mode-specific completed-shot behavior.
class EndlessShots {
public:
    using Fired = std::function<void(unsigned)>;
    using Attached = std::function<void(StompedGrid&, const EggFlight&)>;
    using Resolved = std::function<void(const EndlessImpact&)>;
    explicit EndlessShots(int centerX = 250);
    void reset(std::optional<QueuedEgg> loaded, std::optional<QueuedEgg> held);
    void load(QueuedEgg egg);
    void transformLoaded(unsigned type,std::optional<unsigned> bonus={}); // In-place native flash fields only.
    void aim(int angle);
    void positionLoaded();
    void setChargeOffset(int offset);
    // Common Update order: update sling/position, then feeder, then flights.
    // The host may have other operations between these phases.
    void beginTick();
    void updateFeeder(const EggFeeder::NextEgg& next, bool gameOver, bool lost, bool active = true);
    EndlessShotRequest click(const EndlessShotGates& gates, const Fired& fired = {});
    // Attached runs after EggFlight writes the cell and BEFORE matching. The
    // full backend uses it for native SetCell dynamite/RNG behavior.
    // Resolved runs for each impact before updating the next projectile, so
    // destruction/Tank RNG remains interleaved with later SetCell callbacks.
    std::vector<EndlessImpact> updateFlights(StompedGrid& grid, int width, const Attached& attached = {}, const Resolved& resolved = {}, const EggFlight::DynamicCollision& dynamic = {});
    const std::optional<EggFlight>& loaded() const { return loaded_; }
    float loadedSpark() const { return loadedSpark_; }
    float& loadedSparkForDraw() { return loadedSpark_; }
    const EggFeeder& feeder() const { return feeder_; }
    EggFeeder& feederForDraw() { return feeder_; }
    const std::vector<EndlessFlyingEgg>& flights() const { return flights_; }
    std::vector<EndlessFlyingEgg>& flightsForDraw() { return flights_; }
    const SlingshotMotion& launcher() const { return launcher_; }
    SlingshotMotion& launcher() { return launcher_; }
    std::optional<std::uint64_t> bandFlight() const { return bandFlight_; }
    std::uint32_t acceptedClicks() const { return acceptedClicks_; }
    bool started() const { return started_; }
    void resetStartFlag() { started_ = false; } // Native per-fragment game+176; retain sling/feeder/flights.
    std::optional<unsigned> lastFired() const { return lastFired_; }
private:
    friend struct StompedSnapshotCodec;
    int center_, angle_ = 0, chargeOffset_ = 0;
    std::optional<EggFlight> loaded_;
    float loadedSpark_ = 0;
    EggFeeder feeder_;
    SlingshotMotion launcher_;
    std::vector<EndlessFlyingEgg> flights_;
    std::uint64_t nextId_ = 0;
    std::optional<std::uint64_t> bandFlight_;
    std::optional<unsigned> lastFired_;
    std::uint32_t acceptedClicks_ = 0;
    bool started_ = false;
};
