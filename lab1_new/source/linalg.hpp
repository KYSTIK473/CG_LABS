#pragma once

#include <cmath>

// y вверх, камера смотрит вдоль -z, экран vulkan: y вниз, глубина 0..1
namespace linalg {

constexpr float pi = 3.14159265358979323846f;

inline float radians(float degrees) { return degrees * (pi / 180.0f); }

struct Vec3 {
	float x, y, z;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline Vec3 operator*(Vec3 v, float s) { return { v.x * s, v.y * s, v.z * s }; }

inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

inline Vec3 cross(Vec3 a, Vec3 b) {
	return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

inline Vec3 normalize(Vec3 v) { return v * (1.0f / std::sqrt(dot(v, v))); }

// матрица 4x4 по столбцам
struct Mat4 {
	float m[16];

	float& operator()(int row, int col) { return m[col * 4 + row]; }
	float operator()(int row, int col) const { return m[col * 4 + row]; }
};

// матрица из строк
inline Mat4 rows(float a00, float a01, float a02, float a03,
                 float a10, float a11, float a12, float a13,
                 float a20, float a21, float a22, float a23,
                 float a30, float a31, float a32, float a33) {
	return {{ a00, a10, a20, a30,
	          a01, a11, a21, a31,
	          a02, a12, a22, a32,
	          a03, a13, a23, a33 }};
}

inline Mat4 operator*(const Mat4& a, const Mat4& b) {
	Mat4 r{};
	for (int row = 0; row < 4; ++row)
		for (int col = 0; col < 4; ++col)
			for (int k = 0; k < 4; ++k)
				r(row, col) += a(row, k) * b(k, col);
	return r;
}

// аффинные преобразования

inline Mat4 translation(Vec3 t) {
	return rows(1, 0, 0, t.x,
	            0, 1, 0, t.y,
	            0, 0, 1, t.z,
	            0, 0, 0, 1);
}

inline Mat4 scaling(Vec3 s) {
	return rows(s.x, 0,   0,   0,
	            0,   s.y, 0,   0,
	            0,   0,   s.z, 0,
	            0,   0,   0,   1);
}

inline Mat4 rotationX(float a) {
	float c = std::cos(a), s = std::sin(a);
	return rows(1, 0,  0, 0,
	            0, c, -s, 0,
	            0, s,  c, 0,
	            0, 0,  0, 1);
}

inline Mat4 rotationY(float a) {
	float c = std::cos(a), s = std::sin(a);
	return rows( c, 0, s, 0,
	             0, 1, 0, 0,
	            -s, 0, c, 0,
	             0, 0, 0, 1);
}

inline Mat4 rotationZ(float a) {
	float c = std::cos(a), s = std::sin(a);
	return rows(c, -s, 0, 0,
	            s,  c, 0, 0,
	            0,  0, 1, 0,
	            0,  0, 0, 1);
}

// камера

// сдвигаем мир, чтобы камера была в нуле
inline Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up) {
	Vec3 f = normalize(target - eye); // вперёд
	Vec3 r = normalize(cross(f, up)); // вправо
	Vec3 u = cross(r, f);             // вверх
	return rows( r.x,  r.y,  r.z, -dot(r, eye),
	             u.x,  u.y,  u.z, -dot(u, eye),
	            -f.x, -f.y, -f.z,  dot(f, eye),
	             0,    0,    0,    1);
}

// проекции под vulkan

// коробка видимости -> экран
inline Mat4 orthographic(float l, float r, float b, float t, float n, float f) {
	return rows(2 / (r - l), 0,            0,           -(r + l) / (r - l),
	            0,          -2 / (t - b),  0,            (t + b) / (t - b),
	            0,           0,           -1 / (f - n), -n / (f - n),
	            0,           0,            0,            1);
}

// fovy в радианах, aspect = ширина / высота
inline Mat4 perspective(float fovy, float aspect, float n, float f) {
	float g = 1.0f / std::tan(fovy / 2);
	return rows(g / aspect, 0,  0,           0,
	            0,         -g,  0,           0,
	            0,          0,  f / (n - f), n * f / (n - f),
	            0,          0, -1,           0);
}

} // namespace linalg