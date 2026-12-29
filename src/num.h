/* Math functions that give the same result on every computer. */
#pragma once
#include <initializer_list>

namespace num {
constexpr double PI = 3.141592653589793;
double sin(double x);
double cos(double x);
double exp(double x);
double pow(double x, double y);
double atan2(double y, double x);
double hypot(double a, double b);
double round(double x);
}  // namespace num
