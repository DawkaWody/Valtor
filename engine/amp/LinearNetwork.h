#pragma once

#include <array>
#include <cstddef>

namespace valtor::engine {

/// A voltage or current as a sum of everything a network remembers, such as the voltages
/// of its capacitors, and its input.
template <std::size_t Size>
struct NetworkExpression {
    std::array<double, Size> memory{};
    double input = 0.0;

    friend constexpr NetworkExpression
    operator+(const NetworkExpression& a, const NetworkExpression& b) noexcept {
        NetworkExpression sum{.memory = {}, .input = a.input + b.input};
        for (std::size_t i = 0; i < Size; ++i) {
            sum.memory[i] = a.memory[i] + b.memory[i];
        }
        return sum;
    }

    friend constexpr NetworkExpression
    operator*(double factor, const NetworkExpression& a) noexcept {
        NetworkExpression product{.memory = {}, .input = factor * a.input};
        for (std::size_t i = 0; i < Size; ++i) {
            product.memory[i] = factor * a.memory[i];
        }
        return product;
    }

    friend constexpr NetworkExpression
    operator-(const NetworkExpression& a, const NetworkExpression& b) noexcept {
        return a + -1.0 * b;
    }
};

/// The input of a network as an expression.
template <std::size_t Size>
inline constexpr NetworkExpression<Size> networkInput{.memory = {}, .input = 1.0};

/// One of the remembered values as an expression.
template <std::size_t Size>
[[nodiscard]] constexpr NetworkExpression<Size> networkMemory(std::size_t index) noexcept {
    NetworkExpression<Size> expression;
    expression.memory[index] = 1.0;
    return expression;
}

/// How fast each remembered value changes, and the output voltage.
template <std::size_t Size>
struct NetworkEquations {
    std::array<NetworkExpression<Size>, Size> changePerSecond;
    NetworkExpression<Size> output;
};

/// Plays one channel through a circuit of resistors, capacitors and coils, given by its
/// equations. Its memory are real voltages and currents, which stay valid when a
/// resistance changes. So knobs can turn without clicks.
template <std::size_t Size>
class LinearNetwork {
public:
    /// Call setEquations afterwards.
    void prepare(double newSampleRate) noexcept {
        halfStep = 0.5 / newSampleRate;
        reset();
    }

    void reset() noexcept {
        memory = {};
        previousInput = 0.0;
    }

    /// Uses the trapezoidal rule, which is the bilinear transform in this form:
    /// (1 - hA) next = (1 + hA) now + hB (input + previous input)
    void setEquations(const NetworkEquations<Size>& equations) noexcept {
        Matrix implicitPart{};
        Matrix explicitPart{};
        for (std::size_t row = 0; row < Size; ++row) {
            for (std::size_t column = 0; column < Size; ++column) {
                const double identity = row == column ? 1.0 : 0.0;
                const double change = halfStep * equations.changePerSecond[row].memory[column];
                implicitPart[row][column] = identity - change;
                explicitPart[row][column] = identity + change;
            }
        }
        const Matrix solution = inverse(implicitPart);
        transition = {};
        inputGains = {};
        for (std::size_t row = 0; row < Size; ++row) {
            for (std::size_t i = 0; i < Size; ++i) {
                inputGains[row] += solution[row][i] * halfStep * equations.changePerSecond[i].input;
                for (std::size_t column = 0; column < Size; ++column) {
                    transition[row][column] += solution[row][i] * explicitPart[i][column];
                }
            }
        }
        outputGains = equations.output.memory;
        outputInputGain = equations.output.input;
    }

    [[nodiscard]] double process(double input) noexcept {
        const double inputSum = input + previousInput;
        previousInput = input;
        Vector next{};
        for (std::size_t row = 0; row < Size; ++row) {
            next[row] = inputGains[row] * inputSum;
            for (std::size_t column = 0; column < Size; ++column) {
                next[row] += transition[row][column] * memory[column];
            }
        }
        memory = next;
        double output = outputInputGain * input;
        for (std::size_t i = 0; i < Size; ++i) {
            output += outputGains[i] * next[i];
        }
        return output;
    }

private:
    using Vector = std::array<double, Size>;
    using Matrix = std::array<Vector, Size>;

    [[nodiscard]] static Matrix inverse(const Matrix& m) noexcept {
        if constexpr (Size == 3) {
            return inverseFromCofactors(m);
        } else {
            return inverseByElimination(m);
        }
    }

    /// By Gauss-Jordan elimination. It needs no row swaps, because the matrix of a passive
    /// circuit at a small time step is close to the identity.
    [[nodiscard]] static Matrix inverseByElimination(Matrix m) noexcept {
        Matrix result{};
        for (std::size_t i = 0; i < Size; ++i) {
            result[i][i] = 1.0;
        }
        for (std::size_t pivot = 0; pivot < Size; ++pivot) {
            const double scale = 1.0 / m[pivot][pivot];
            for (std::size_t column = 0; column < Size; ++column) {
                m[pivot][column] *= scale;
                result[pivot][column] *= scale;
            }
            for (std::size_t row = 0; row < Size; ++row) {
                if (row == pivot) {
                    continue;
                }
                const double factor = m[row][pivot];
                for (std::size_t column = 0; column < Size; ++column) {
                    m[row][column] -= factor * m[pivot][column];
                    result[row][column] -= factor * result[pivot][column];
                }
            }
        }
        return result;
    }

    /// For three values. The sound that the user approved was made with this version, and
    /// another order of rounding would change its last digits.
    [[nodiscard]] static Matrix inverseFromCofactors(const Matrix& m) noexcept {
        const auto cofactor = [&m](std::size_t row, std::size_t column) {
            const std::size_t row1 = (row + 1) % 3;
            const std::size_t row2 = (row + 2) % 3;
            const std::size_t column1 = (column + 1) % 3;
            const std::size_t column2 = (column + 2) % 3;
            return m[row1][column1] * m[row2][column2] - m[row1][column2] * m[row2][column1];
        };
        const double determinant =
            m[0][0] * cofactor(0, 0) + m[0][1] * cofactor(0, 1) + m[0][2] * cofactor(0, 2);
        Matrix result{};
        for (std::size_t row = 0; row < 3; ++row) {
            for (std::size_t column = 0; column < 3; ++column) {
                result[row][column] = cofactor(column, row) / determinant;
            }
        }
        return result;
    }

    double halfStep = 0.0;
    Matrix transition{};
    Vector inputGains{};
    Vector outputGains{};
    double outputInputGain = 0.0;
    Vector memory{};
    double previousInput = 0.0;
};

} // namespace valtor::engine
