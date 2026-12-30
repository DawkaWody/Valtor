#pragma once

#include <array>

namespace valtor::engine {

/// Two germanium transistors that amplify until they clip, for one channel. The
/// second feeds back into the first, which holds both at their working points.
///
/// The whole circuit is solved at once, because its parts can't be separated: the
/// first transistor loads the guitar, and loud notes shift the bias of both. That
/// makes the clipping lopsided and lets it clean up when the guitar is turned down.
///
/// Circuit: "Dallas Arbiter Fuzz Face", Silicon Chip, December 2024. Transistors:
/// the Ebers-Moll equations with values measured from an OC44 by B. Holmes,
/// M. Holters and M. van Walstijn, "Comparison of Germanium Bipolar Junction
/// Transistor Models for Real-time Circuit Simulation", DAFx-17, table 1. The
/// original has PNP transistors and a negative supply. Here everything is mirrored.
class TransistorPairFuzz {
public:
    /// Finds the working point, which takes a few microseconds.
    TransistorPairFuzz() noexcept;

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    /// Position of the fuzz pot, from 0 to 1. Safe to move while playing.
    void setFuzz(double position) noexcept;

    /// Takes the volts of the guitar without load. Returns the voltage at the second
    /// collector, relative to its working point.
    [[nodiscard]] double process(double guitarVolts) noexcept;

private:
    static constexpr std::size_t numNodes = 4;
    /// Base and collector of the first transistor, then emitter and collector of the
    /// second. The first collector is also the second base.
    using Nodes = std::array<double, numNodes>;

    /// What the capacitors and the coil add to the equations for one sample.
    struct Surroundings {
        double sourceConductance = 0.0;
        double sourceAmperes = 0.0;
        double bypassConductance = 0.0;
        double bypassAmperes = 0.0;
        double junctionConductance = 0.0;
        std::array<double, 2> junctionVolts{};
    };

    /// Newton's method, starting from the given voltages. Returns false if it
    /// ran out of attempts.
    static bool solve(Nodes& nodes, const Surroundings& around, int maximumIterations) noexcept;

    Nodes idleNodes{};
    Nodes nodes{};
    Nodes previousNodes{};
    double rate = 0.0;
    Surroundings surroundings;

    // Coil, resistance and input capacitor between the guitar and the first base.
    double coilOhms = 0.0;
    double inputVoltsPerAmpere = 0.0;
    double sourceAmperes = 0.0;
    double coilVolts = 0.0;
    double inputCapacitorVolts = 0.0;

    // Capacitor beside the second emitter resistor.
    double bypassVoltsPerAmpere = 0.0;
    double bypassVolts = 0.0;
};

} // namespace valtor::engine
