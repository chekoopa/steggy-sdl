#include "endless_shots.h"
#include <stdexcept>

EndlessShots::EndlessShots(int centerX) : center_(centerX)
{
    // Use the common launch validation before retaining a position.
    EggFlight::launch(centerX,0,1);
    feeder_.reset(center_,{});
}
void EndlessShots::reset(std::optional<QueuedEgg> loaded, std::optional<QueuedEgg> held)
{
    if (loaded) { EggFlight::launch(center_,0,loaded->type,loaded->bonus); }
    if (held) { EggFlight::launch(center_,0,held->type,held->bonus); }
    loaded_.reset(); loadedSpark_ = 0; angle_ = 0; chargeOffset_ = 0;
    feeder_.reset(center_,held); launcher_ = SlingshotMotion{};
    flights_.clear(); nextId_ = 0; bandFlight_.reset(); lastFired_.reset();
    acceptedClicks_ = 0; started_ = false;
    if (loaded) { load(*loaded); }
}
void EndlessShots::load(QueuedEgg egg)
{
    loaded_ = EggFlight::launch(center_,angle_,egg.type,egg.bonus);
    loadedSpark_ = 0;
}
void EndlessShots::transformLoaded(unsigned type,std::optional<unsigned> bonus)
{
    if(type>20 || (bonus && *bonus>10)) { throw std::invalid_argument("Unsupported flash egg"); }
    if(!loaded_) { return; }
    loaded_->type_=type;
    if(bonus) { loaded_->bonus_=*bonus; }
}
void EndlessShots::aim(int angle)
{
    // Validate before changing the retained direction.
    launcher_.aim(angle); angle_ = angle; positionLoaded();
}
void EndlessShots::positionLoaded()
{
    if (loaded_) {
        loaded_ = EggFlight::launch(center_,angle_,loaded_->type(),loaded_->bonus());
        loaded_->placeLoaded(loaded_->x(),loaded_->y()+float(chargeOffset_));
    }
}
void EndlessShots::setChargeOffset(int offset)
{
    if (offset < 0 || offset > 56) { throw std::invalid_argument("Unsupported Endless charge offset"); }
    chargeOffset_ = offset; launcher_.setVerticalOffset(offset); positionLoaded();
}
void EndlessShots::beginTick()
{
    launcher_.update(); positionLoaded();
}
void EndlessShots::updateFeeder(const EggFeeder::NextEgg& next, bool gameOver, bool lost, bool active)
{
    const auto egg = feeder_.update(center_,gameOver,next,active);
    if (egg && !loaded_ && !lost) {
        // 0x4011F0 hands over at the catch position, not the aimed position.
        load(egg->egg); loaded_->placeLoaded(egg->x,egg->y); loadedSpark_ = egg->spark;
    }
}
EndlessShotRequest EndlessShots::click(const EndlessShotGates& gates, const Fired& fired)
{
    if (gates.inputBlocked580 == 1 || gates.countdown336 > 0 || gates.aimOnly128 == 1 ||
        gates.dialog340 || gates.lost304 || gates.gameOver305) { return {}; }
    EndlessShotRequest result{true,{}};
    // 0x4012A0 can decline launch; 0x404980 still records an accepted click.
    if (loaded_ && gates.chargeFlash2724 != 1) {
        const auto id = nextId_++;
        flights_.push_back({*loaded_,true,id});
        result.flightId = id; bandFlight_ = id;
        lastFired_ = loaded_->type();
        if (fired) { fired(*lastFired_); }
        launcher_.hand(SlingshotMotion::EggPosition{loaded_->x(),loaded_->y()});
        launcher_.fire(loaded_->velocityX(),loaded_->velocityY());
        loaded_.reset(); feeder_.shoot();
    }
    ++acceptedClicks_; started_ = true;
    return result;
}
std::vector<EndlessImpact> EndlessShots::updateFlights(StompedGrid& grid, int width, const Attached& attached, const Resolved& resolved, const EggFlight::DynamicCollision& dynamic)
{
    std::vector<EndlessImpact> outcomes;
    for (std::size_t i = 0; i < flights_.size();) {
        auto& flight = flights_[i];
        const int beforeX = int(flight.egg.x());
        flight.egg.update(grid,width,dynamic);
        if ((beforeX > 250 && flight.egg.x() < 250) || (beforeX < 250 && flight.egg.x() > 250)) {
            flight.foreground = false;
        }
        if (flight.egg.state() == EggFlight::State::Flying) { ++i; continue; }
        EndlessImpact impact{flight.id,flight.egg.type(),flight.egg.bonus(),flight.egg.state(),flight.egg.landing(),{}, {}};
        // 0x4152F0 subtracts 16 before truncation; 0x415A20 adds it back.
        impact.worldX = int(flight.egg.x()-16.f)+16; impact.worldY = int(flight.egg.y()-16.f)+16;
        if (impact.state == EggFlight::State::Attached) {
            if (attached) { attached(grid,flight.egg); }
            impact.resolution = resolveEggMatch(grid,impact.cell,impact.type);
        } else if (impact.state == EggFlight::State::Detonated) {
            impact.resolution = resolveBombBlast(grid,impact.cell);
            impact.recoilY = -50;
        }
        if (resolved) { resolved(impact); }
        outcomes.push_back(std::move(impact));
        if (bandFlight_ == flight.id) { bandFlight_.reset(); launcher_.endFlight(); }
        flights_.erase(flights_.begin()+std::ptrdiff_t(i));
    }
    return outcomes;
}
