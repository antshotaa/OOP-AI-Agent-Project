#include "calc_tool.h"

#include <charconv>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace {
class Expression {
public:
    explicit Expression(std::string_view text) : text_(text) {}

    double evaluate() {
        const auto result = sum();
        skipSpace();
        if (position_ != text_.size() || !std::isfinite(result)) {
            throw std::invalid_argument("Invalid or out-of-range expression");
        }
        return result;
    }

private:
    void skipSpace() {
        while (position_ < text_.size() &&
               std::isspace(static_cast<unsigned char>(text_[position_]))) ++position_;
    }

    bool take(char ch) {
        skipSpace();
        if (position_ == text_.size() || text_[position_] != ch) return false;
        ++position_;
        return true;
    }

    double sum() {
        auto value = product();
        for (;;) {
            if (take('+')) value += product();
            else if (take('-')) value -= product();
            else return value;
        }
    }

    double product() {
        auto value = factor(0);
        for (;;) {
            if (take('*')) value *= factor(0);
            else if (take('/')) {
                const auto divisor = factor(0);
                if (divisor == 0) throw std::invalid_argument("Division by zero");
                value /= divisor;
            } else return value;
        }
    }

    double factor(int signs) {
        if (signs > 64) throw std::invalid_argument("Too many unary operators");
        if (take('+')) return factor(signs + 1);
        if (take('-')) return -factor(signs + 1);
        if (take('(')) {
            if (++depth_ > 64) throw std::invalid_argument("Expression is nested too deeply");
            const auto value = sum();
            --depth_;
            if (!take(')')) throw std::invalid_argument("Expected ')'");
            return value;
        }
        skipSpace();
        double value = 0;
        const auto* start = text_.data() + position_;
        const auto [end, error] = std::from_chars(start, text_.data() + text_.size(), value);
        if (error != std::errc{} || !std::isfinite(value)) {
            throw std::invalid_argument("Expected a number. Substitute the actual values from the previous tool results.");
        }
        position_ += static_cast<std::size_t>(end - start);
        return value;
    }

    std::string_view text_;
    std::size_t position_ = 0;
    int depth_ = 0;
};
}

std::string Calculator::name() const { return "calculator"; }

std::string Calculator::description() const {
    return "Evaluate arithmetic with numeric literals, +, -, *, /, and parentheses. "
           "First obtain any missing values from their source and substitute the exact numbers.";
}

nlohmann::json Calculator::exec(nlohmann::json& args) {
    try {
        const auto expression = args.at("expression").get<std::string>();
        if (expression.empty() || expression.size() > 4096) {
            throw std::invalid_argument("Expression must be 1 to 4096 bytes");
        }
        const auto result = Expression(expression).evaluate();
        constexpr double maxExactInteger = 9007199254740991.0;
        if (std::trunc(result) == result && std::abs(result) <= maxExactInteger) {
            return {{"success", true}, {"expression", expression},
                    {"result", static_cast<std::int64_t>(result)}};
        }
        return {{"success", true}, {"expression", expression}, {"result", result}};
    } catch (const std::exception& error) {
        return {{"success", false}, {"error", error.what()}};
    }
}

nlohmann::json Calculator::parameters() const {
    return {{"type", "object"}, {"properties", {{"expression", {{"type", "string"}}}}},
            {"required", {"expression"}}};
}
