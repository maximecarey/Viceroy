#pragma once

#include <cstdint>
#include <deque>
#include <random>

namespace Viceroy::AI {

/**
 * Abstraction over pseudo-random generation so all DOS-faithful AI formulas
 * remain deterministic and testable in unit tests while supporting seeded
 * runtime variability.
 */
class IAIRandomSource {
public:
    virtual ~IAIRandomSource() = default;

    /**
     * Draw an integer uniformly in [minInclusive, maxInclusive].
     * Returns minInclusive if maxInclusive <= minInclusive.
     */
    virtual int nextInt(int minInclusive, int maxInclusive) = 0;

    /**
     * Draw an integer in [0, upperExclusive - 1]. Returns 0 if upperExclusive <= 1.
     */
    virtual int roll(int upperExclusive) = 0;

    /**
     * Returns true with probability clamp(percent, 0, 100)%.
     */
    virtual bool chance(int percent) = 0;

    /**
     * Draw a floating-point value in [0.0, 1.0).
     */
    virtual double nextDouble() = 0;
};

/**
 * Standard Mersenne Twister RNG source for production gameplay.
 */
class StdRandomSource final : public IAIRandomSource {
public:
    explicit StdRandomSource(uint32_t seed = std::random_device{}())
        : rng_(seed) {}

    void reseed(uint32_t seed) { rng_.seed(seed); }

    int nextInt(int minInclusive, int maxInclusive) override {
        if (maxInclusive <= minInclusive) {
            return minInclusive;
        }
        std::uniform_int_distribution<int> dist(minInclusive, maxInclusive);
        return dist(rng_);
    }

    int roll(int upperExclusive) override {
        if (upperExclusive <= 1) {
            return 0;
        }
        return nextInt(0, upperExclusive - 1);
    }

    bool chance(int percent) override {
        if (percent <= 0) return false;
        if (percent >= 100) return true;
        return roll(100) < percent;
    }

    double nextDouble() override {
        std::uniform_real_distribution<double> dist(0.0, 1.0);
        return dist(rng_);
    }

private:
    std::mt19937 rng_;
};

/**
 * Deterministic RNG with optional pre-queued roll overrides for reproducible
 * unit testing of edge cases (ambushes, peace negotiations, Spanish succession, etc.).
 */
class DeterministicRandomSource final : public IAIRandomSource {
public:
    explicit DeterministicRandomSource(uint32_t seed = 0x1492u)
        : rng_(seed) {}

    void reseed(uint32_t seed) {
        rng_.seed(seed);
        overrideRolls_.clear();
    }

    void pushRoll(int value) {
        overrideRolls_.push_back(value);
    }

    void clearQueue() {
        overrideRolls_.clear();
    }

    int nextInt(int minInclusive, int maxInclusive) override {
        if (maxInclusive <= minInclusive) {
            return minInclusive;
        }
        if (!overrideRolls_.empty()) {
            int raw = overrideRolls_.front();
            overrideRolls_.pop_front();
            int span = maxInclusive - minInclusive + 1;
            int clamped = ((raw % span) + span) % span;
            return minInclusive + clamped;
        }
        std::uniform_int_distribution<int> dist(minInclusive, maxInclusive);
        return dist(rng_);
    }

    int roll(int upperExclusive) override {
        if (upperExclusive <= 1) {
            return 0;
        }
        if (!overrideRolls_.empty()) {
            int raw = overrideRolls_.front();
            overrideRolls_.pop_front();
            return ((raw % upperExclusive) + upperExclusive) % upperExclusive;
        }
        return nextInt(0, upperExclusive - 1);
    }

    bool chance(int percent) override {
        if (percent <= 0) return false;
        if (percent >= 100) return true;
        return roll(100) < percent;
    }

    double nextDouble() override {
        std::uniform_real_distribution<double> dist(0.0, 1.0);
        return dist(rng_);
    }

private:
    std::mt19937 rng_;
    std::deque<int> overrideRolls_;
};

} // namespace Viceroy::AI
