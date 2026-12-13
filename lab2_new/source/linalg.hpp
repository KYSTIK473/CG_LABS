#pragma once

#include <cmath>

// Minimal linear algebra for the labs.
// Conventions: right-handed world space with Y up, camera looks along -Z,
// Vulkan clip space (Y points down, depth in [0; 1]).
namespace linalg {

constexpr float pi = 3.14159265358979323846f;

inline float radians(float degrees) {
	return degrees * (pi / 180.0f);
}

struct Vec3 {
	float x, y, z;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline Vec3 operator*(Vec3 v, float s) { return { v.x * s, v.y * s, v.z * s }; }

inline float dot(Vec3 a, Vec3 b) {
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline Vec3 cross(Vec3 a, Vec3 b) {
	return {
		a.y * b.z - a.z * b.y,
		a.z * b.x - a.x * b.z,
		a.x * b.y - a.y * b.x,
	};
}

inline Vec3 normalize(Vec3 v) {
	return v * (1.0f / std::sqrt(dot(v, v)));
}

// 4x4 matrix stored in column-major order, same as GLSL mat4 in std140 layout.
struct Mat4 {
	float m[16]; // m[column * 4 + row]

	float& operator()(int row, int column) { return m[column * 4 + row]; }
	float operator()(int row, int column) const { return m[column * 4 + row]; }
};

// Builds a matrix from values written row by row, as in math notation.
inline Mat4 rows(float a00, float a01, float a02, float a03,
                 float a10, float a11, float a12, float a13,
                 float a20, float a21, float a22, float a23,
                 float a30, float a31, float a32, float a33) {
	return {{
		a00, a10, a20, a30,
		a01, a11, a21, a31,
		a02, a12, a22, a32,
		a03, a13, a23, a33,
	}};
}

inline Mat4 identity() {
	return rows(1.0f, 0.0f, 0.0f, 0.0f,
	            0.0f, 1.0f, 0.0f, 0.0f,
	            0.0f, 0.0f, 1.0f, 0.0f,
	            0.0f, 0.0f, 0.0f, 1.0f);
}

inline Mat4 operator*(const Mat4& a, const Mat4& b) {
	Mat4 result{};
	for (int row = 0; row < 4; ++row) {
		for (int column = 0; column < 4; ++column) {
			float sum = 0.0f;
			for (int k = 0; k < 4; ++k) {
				sum += a(row, k) * b(k, column);
			}
			result(row, column) = sum;
		}
	}
	return result;
}

// Affine transformations (homogeneous coordinates, points have w = 1)

inline Mat4 translation(Vec3 t) {
	return rows(1.0f, 0.0f, 0.0f, t.x,
	            0.0f, 1.0f, 0.0f, t.y,
	            0.0f, 0.0f, 1.0f, t.z,
	            0.0f, 0.0f, 0.0f, 1.0f);
}

inline Mat4 scaling(Vec3 s) {
	return rows( s.x, 0.0f, 0.0f, 0.0f,
	            0.0f,  s.y, 0.0f, 0.0f,
	            0.0f, 0.0f,  s.z, 0.0f,
	            0.0f, 0.0f, 0.0f, 1.0f);
}

inline Mat4 rotationX(float angle) {
	const float c = std::cos(angle), s = std::sin(angle);
	return rows(1.0f, 0.0f, 0.0f, 0.0f,
	            0.0f,    c,   -s, 0.0f,
	            0.0f,    s,    c, 0.0f,
	            0.0f, 0.0f, 0.0f, 1.0f);
}

inline Mat4 rotationY(float angle) {
	const float c = std::cos(angle), s = std::sin(angle);
	return rows(   c, 0.0f,    s, 0.0f,
	            0.0f, 1.0f, 0.0f, 0.0f,
	              -s, 0.0f,    c, 0.0f,
	            0.0f, 0.0f, 0.0f, 1.0f);
}

inline Mat4 rotationZ(float angle) {
	const float c = std::cos(angle), s = std::sin(angle);
	return rows(   c,   -s, 0.0f, 0.0f,
	               s,    c, 0.0f, 0.0f,
	            0.0f, 0.0f, 1.0f, 0.0f,
	            0.0f, 0.0f, 0.0f, 1.0f);
}

// Euler angles in radians, applied in X, Y, Z order
inline Mat4 rotation(Vec3 angles) {
	return rotationZ(angles.z) * rotationY(angles.y) * rotationX(angles.x);
}

// View matrix: moves the world so that the camera sits at the origin looking along -Z
inline Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up) {
	const Vec3 f = normalize(target - eye); // forward
	const Vec3 r = normalize(cross(f, up)); // right
	const Vec3 u = cross(r, f);             // true up

	return rows( r.x,  r.y,  r.z, -dot(r, eye),
	             u.x,  u.y,  u.z, -dot(u, eye),
	            -f.x, -f.y, -f.z,  dot(f, eye),
	            0.0f, 0.0f, 0.0f,  1.0f);
}

// Orthographic projection: maps the box [l; r] x [b; t] x [-n; -f] of view space
// to the Vulkan canonical view volume [-1; 1] x [-1; 1] x [0; 1].
// It is a composition of translation and scaling, Y is flipped because Vulkan's Y points down.
inline Mat4 orthographic(float l, float r, float b, float t, float n, float f) {
	return rows(2.0f / (r - l), 0.0f,           0.0f,            -(r + l) / (r - l),
	            0.0f,           -2.0f / (t - b), 0.0f,            (t + b) / (t - b),
	            0.0f,           0.0f,           -1.0f / (f - n), -n / (f - n),
	            0.0f,           0.0f,           0.0f,            1.0f);
}

// Perspective projection with vertical field of view fovy (radians).
// After division by w = -z_view: z = -n maps to depth 0 and z = -f maps to depth 1.
inline Mat4 perspective(float fovy, float aspect, float n, float f) {
	const float g = 1.0f / std::tan(fovy * 0.5f); // focal length

	return rows(g / aspect, 0.0f,  0.0f,         0.0f,
	            0.0f,       -g,    0.0f,         0.0f,
	            0.0f,       0.0f,  f / (n - f),  n * f / (n - f),
	            0.0f,       0.0f,  -1.0f,        0.0f);
}

} // namespace linalg
