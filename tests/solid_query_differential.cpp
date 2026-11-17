#include "original_image.hpp"
#include "solid_queries.hpp"
#include <cmath>
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
double __attribute__((ms_abi)) square_root(double v) { return std::sqrt(v); }
int __attribute__((ms_abi)) finite_double(double v) { return std::isfinite(v); }
int main(int argc, char **argv) {
  if (argc != 2)
    return 2;
  try {
    original_test::Image image(argv[1]);
    image.bind_import("sqrt", &square_root);
    image.bind_import("_finite", &finite_double);
    using FloatNormal = void(__attribute__((ms_abi)) *)(
        const float *, const float *, const float *, float *);
    using DoubleNormal = void(__attribute__((ms_abi)) *)(
        double *, const double *, const double *, const double *, double *);
    auto normalFloat = image.function<FloatNormal>(0x5d82f0);
    auto normalDouble = image.function<DoubleNormal>(0x582220);
    using Ray = bool(__attribute__((ms_abi)) *)(void *);
    using Closest = double(__attribute__((ms_abi)) *)(void *);
    auto ray = image.function<Ray>(0xa3b520);
    auto closest = image.function<Closest>(0xa6b550);
    std::mt19937 random(0xa6b550);
    std::uniform_real_distribution<double> coordinate(-10, 10);
    unsigned hits = 0;
    for (unsigned trial = 0; trial < 20000; ++trial) {
      SolidDoublePoint point, direction;
      SolidDoubleTriangle triangle;
      for (auto &p : triangle)
        for (auto &v : p)
          v = coordinate(random);
      for (unsigned i = 0; i < 3; ++i) {
        point[i] = coordinate(random);
        direction[i] = coordinate(random);
      }
      if (trial % 11 == 0)
        point = triangle[trial % 3];
      if (trial % 17 == 0)
        direction = {1, 0, 0};
      alignas(8) char rayObject[0x48] = {}, distanceObject[0x90] = {};
      std::array<SolidDoublePoint, 2> line{point, direction};
      const void *linePointer = &line, *trianglePointer = &triangle,
                 *pointPointer = &point;
      std::memcpy(rayObject + 0x18, &linePointer, 8);
      std::memcpy(rayObject + 0x20, &trianglePointer, 8);
      bool hit = ray(rayObject);
      auto nativeHit = solid_ray_triangle(point, direction, triangle);
      if (hit != bool(nativeHit) ||
          (hit &&
           (std::memcmp(rayObject + 0x28, &nativeHit->parameter, 8) ||
            std::memcmp(rayObject + 0x30, nativeHit->barycentric.data(), 24))))
        throw std::runtime_error("Ray/triangle differs at trial " +
                                 std::to_string(trial));
      hits += hit;
      std::memcpy(distanceObject + 0x68, &pointPointer, 8);
      std::memcpy(distanceObject + 0x70, &trianglePointer, 8);
      double reference = closest(distanceObject);
      auto native = solid_closest_triangle(point, triangle);
      if (std::memcmp(&reference, &native.squared_distance, 8) ||
          std::memcmp(distanceObject + 0x38, native.point.data(), 24) ||
          std::memcmp(distanceObject + 0x78, native.barycentric.data(), 24)) {
        std::cerr << "reference " << reference << " native "
                  << native.squared_distance << '\n';
        throw std::runtime_error("Point/triangle differs at trial " +
                                 std::to_string(trial));
      }
    }
    unsigned boundaryCases = 0;
    SolidDoubleTriangle unitTriangle{{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}}};
    for (double speed :
         {0., -0., 1e-12, -1e-12, std::nextafter(1e-12, INFINITY),
          std::nextafter(-1e-12, -INFINITY), 1., -1.})
      for (SolidDoublePoint p :
           {SolidDoublePoint{.25, .25, 1}, SolidDoublePoint{.25, .25, -1},
            SolidDoublePoint{0, 0, 0}, SolidDoublePoint{1, 0, 0},
            SolidDoublePoint{1, 1, 0}}) {
        std::array<SolidDoublePoint, 2> line{p, {0, 0, speed}};
        alignas(8) char object[0x48] = {};
        const void *linePointer = &line, *trianglePointer = &unitTriangle;
        std::memcpy(object + 0x18, &linePointer, 8);
        std::memcpy(object + 0x20, &trianglePointer, 8);
        bool hit = ray(object);
        auto native = solid_ray_triangle(line[0], line[1], unitTriangle);
        if (hit != bool(native) ||
            (hit &&
             (std::memcmp(object + 0x28, &native->parameter, 8) ||
              std::memcmp(object + 0x30, native->barycentric.data(), 24))))
          throw std::runtime_error("Ray threshold/edge boundary differs");
        ++boundaryCases;
      }
    bool rejected = false;
    try {
      solid_closest_triangle({0, 0, 0}, SolidDoubleTriangle{});
    } catch (const std::domain_error &) {
      rejected = true;
    }
    if (!rejected)
      throw std::runtime_error("Collapsed triangle distance was not rejected");
    std::cout
        << boundaryCases
        << " original/native ray threshold and edge boundary cases matched\n";
    for (unsigned trial = 0; trial < 10000; ++trial) {
      std::array<SolidPoint, 3> triangle;
      for (auto &p : triangle)
        for (auto &v : p)
          v = float(coordinate(random));
      float scale = std::pow(10.f, float(int(trial % 17) - 8));
      for (auto &p : triangle)
        for (float &v : p)
          v *= scale;
      if (trial % 17 == 0)
        triangle[2] = triangle[1];
      if (trial % 23 == 0)
        triangle[1] = triangle[0];
      SolidDoubleTriangle converted;
      for (unsigned v = 0; v < 3; ++v)
        for (unsigned a = 0; a < 3; ++a)
          converted[v][a] = triangle[v][a];
      SolidPoint referenceFloat;
      SolidDoublePoint referenceDouble;
      normalFloat(triangle[0].data(), triangle[1].data(), triangle[2].data(),
                  referenceFloat.data());
      normalDouble(referenceDouble.data(), converted[0].data(),
                   converted[1].data(), converted[2].data(), nullptr);
      auto nativeFloat = solid_triangle_normal(triangle);
      auto nativeDouble = solid_triangle_normal(converted);
      if (std::memcmp(referenceFloat.data(), nativeFloat.data(), 12) ||
          std::memcmp(referenceDouble.data(), nativeDouble.data(), 24))
        for (unsigned a = 0; a < 3; ++a)
          std::cerr << std::hexfloat << "axis " << a << " float "
                    << referenceFloat[a] << " " << nativeFloat[a] << " double "
                    << referenceDouble[a] << " " << nativeDouble[a] << '\n';
      if (std::memcmp(referenceFloat.data(), nativeFloat.data(), 12) ||
          std::memcmp(referenceDouble.data(), nativeDouble.data(), 24))
        throw std::runtime_error(
            "Original/native triangle normals differ at trial " +
            std::to_string(trial));
    }
    std::cout << "10000 original/native float and double triangle normals "
                 "matched bit-for-bit\n";
    std::cout << "20000 original/native ray and point triangle queries matched "
                 "bit-for-bit, including "
              << hits << " ray hits\n";
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
