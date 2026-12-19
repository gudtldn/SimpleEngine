#include "gtest/gtest.h"
#include "SimpleEngine/Core/Math/Math.h"

#include <type_traits>

using namespace se;
using namespace math;

template <traits::FloatingType T>
constexpr T EPSILON = std::numeric_limits<T>::epsilon() * 10;

class MathLiteralsTest : public ::testing::Test{};
class MathVector2Test : public ::testing::Test{};
class MathVector3Test : public ::testing::Test{};
class MathVector4Test : public ::testing::Test{};
class MathQuaternionTest : public ::testing::Test{};
class MathRotatorTest : public ::testing::Test{};
class MathMatrix4x4Test : public ::testing::Test{};

// Vector3의 세 성분을 비교합니다.
template <typename T>
void expect_vector3_near(const Vector3Impl<T>& actual, const Vector3Impl<T>& expected, std::type_identity_t<T> tolerance)
{
    EXPECT_NEAR(actual.x, expected.x, tolerance);
    EXPECT_NEAR(actual.y, expected.y, tolerance);
    EXPECT_NEAR(actual.z, expected.z, tolerance);
}

// q와 -q는 같은 회전이므로 내적의 부호를 맞춘 뒤 네 성분을 비교합니다.
template <typename T>
void expect_same_rotation(const QuaternionImpl<T>& actual, const QuaternionImpl<T>& expected, std::type_identity_t<T> tolerance)
{
    const T dot = actual.x * expected.x + actual.y * expected.y + actual.z * expected.z + actual.w * expected.w;
    const T sign = (dot >= 0) ? static_cast<T>(1) : static_cast<T>(-1);
    EXPECT_NEAR(actual.x * sign, expected.x, tolerance);
    EXPECT_NEAR(actual.y * sign, expected.y, tolerance);
    EXPECT_NEAR(actual.z * sign, expected.z, tolerance);
    EXPECT_NEAR(actual.w * sign, expected.w, tolerance);
}

// 행렬의 16개 값을 비교합니다.
template <typename T>
void expect_matrix_near(const Matrix4x4Impl<T>& actual, const Matrix4x4Impl<T>& expected, std::type_identity_t<T> tolerance)
{
    for (usize i = 0; i < 4; ++i)
    {
        for (usize j = 0; j < 4; ++j)
        {
            EXPECT_NEAR((actual[i, j]), (expected[i, j]), tolerance) << "at [" << i << ", " << j << "]";
        }
    }
}

// 방향 벡터(w = 0)를 행벡터 방식으로 회전시킨 결과를 비교합니다.
template <typename T>
void expect_rotated_direction(const Matrix4x4Impl<T>& m, const Vector3Impl<T>& dir, const Vector3Impl<T>& expected)
{
    const Vector4Impl<T> result = Vector4Impl<T>{ dir, 0 } * m;
    expect_vector3_near(Vector3Impl<T>{ result }, expected, EPSILON<T> * 100);
}

// 회전 행렬의 0·1·2행은 Right(X)·Forward(Y)·Up(Z) 축이 회전된 방향입니다.
template <typename T>
Vector3Impl<T> matrix_row(const Matrix4x4Impl<T>& m, usize row)
{
    return Vector3Impl<T>{ m[row, 0], m[row, 1], m[row, 2] };
}


TEST_F(MathLiteralsTest, AngleType_ConstructionAndLiterals)
{
    // Direct construction
    {
        Degree<f64> d(90.0);
        EXPECT_EQ(d.value, 90.0);

        Radian<f32> r(1.57f);
        EXPECT_EQ(r.value, 1.57f);
    }

    // User-defined literals
    {
        auto d_double = 180.0_deg;
        EXPECT_EQ(d_double.value, 180.0);
        static_assert(std::same_as<decltype(d_double), Degree<f64>>);

        auto d_ull = 90_deg;
        EXPECT_EQ(d_ull.value, 90.0);
        static_assert(std::same_as<decltype(d_ull), Degree<f64>>);

        auto r_float = 3.14_radf;
        EXPECT_EQ(r_float.value, 3.14f);
        static_assert(std::same_as<decltype(r_float), Radian<f32>>);
    }

    // Construction from different floating type
    {
        Degree<f32> d_float(45.0f);
        Degree<f64> d_double(d_float);
        EXPECT_DOUBLE_EQ(d_double.value, 45.0);
    }
}

TEST_F(MathLiteralsTest, AngleType_UnitConversions)
{
    // Degree to Radian
    {
        auto deg = 90.0_deg;
        auto rad = Radian<f64>(deg); // 명시적 생성자 호출

        EXPECT_DOUBLE_EQ(rad.value, std::numbers::pi / 2.0);
    }

    // Radian to Degree
    {
        auto rad = Radian<f32>(std::numbers::pi_v<f32>);
        auto deg = Degree<f32>(rad); // 명시적 생성자 호출

        EXPECT_FLOAT_EQ(deg.value, 180.0f);
    }

    // Explicit cast operator
    {
        auto deg = 180.0_deg;
        auto rad = static_cast<Radian<f64>>(deg);

        EXPECT_DOUBLE_EQ(rad.value, std::numbers::pi);
    }

    // Conversion to underlying numeric type
    {
        auto deg = 45.0_deg;
        f64 value = static_cast<f64>(deg);
        EXPECT_DOUBLE_EQ(value, 45.0);

        f64 value_from_op = *deg;
        EXPECT_DOUBLE_EQ(value_from_op, 45.0);
    }
}

TEST_F(MathLiteralsTest, AngleType_ArithmeticOperations)
{
    auto d1 = 90.0_deg;
    auto d2 = 45.0_deg;

    // Angle + Angle
    {
        auto result = d1 + d2;
        EXPECT_DOUBLE_EQ(result.value, 135.0);
        static_assert(std::same_as<decltype(result), Degree<f64>>);
    }

    // Angle - Angle
    {
        auto result = d1 - d2;
        EXPECT_DOUBLE_EQ(result.value, 45.0);
    }

    // Angle * scalar
    {
        auto result = d1 * 2.0;
        EXPECT_DOUBLE_EQ(result.value, 180.0);
    }

    // scalar * Angle
    {
        auto result = 0.5 * d1;
        EXPECT_DOUBLE_EQ(result.value, 45.0);
    }

    // Unary minus
    {
        auto result = -d1;
        EXPECT_DOUBLE_EQ(result.value, -90.0);
    }

    // Compound assignment
    {
        auto d_copy = d1;
        d_copy += d2;
        EXPECT_DOUBLE_EQ(d_copy.value, 135.0);

        d_copy -= 90.0_deg;
        EXPECT_DOUBLE_EQ(d_copy.value, 45.0);

        d_copy *= 4.0;
        EXPECT_DOUBLE_EQ(d_copy.value, 180.0);
    }
}

TEST_F(MathLiteralsTest, AngleType_ComparisonOperations)
{
    auto d1 = 90.0_deg;
    auto d2 = 90.0_deg;
    auto d3 = 180.0_deg;

    EXPECT_EQ(d1, d2);
    EXPECT_NE(d1, d3);
    EXPECT_LT(d1, d3);
    EXPECT_GT(d3, d2);
    EXPECT_LE(d1, d2);
    EXPECT_LE(d1, d3);
    EXPECT_GE(d3, d1);
}

TEST_F(MathLiteralsTest, AngleType_ConstexprEvaluation)
{
    constexpr auto DEG_AT_COMPILE_TIME = 90.0_degf;
    constexpr auto RAD_AT_COMPILE_TIME = Radian<f32>(DEG_AT_COMPILE_TIME);
    constexpr auto CALCULATED_AT_COMPILE_TIME = RAD_AT_COMPILE_TIME * 2.0f;

    // Check if the final value is correct
    EXPECT_FLOAT_EQ(CALCULATED_AT_COMPILE_TIME.value, std::numbers::pi_v<f32>);

    // Statically assert to be absolutely sure it's constexpr
    static_assert(CALCULATED_AT_COMPILE_TIME.value > 3.14f && CALCULATED_AT_COMPILE_TIME.value < 3.15f);
}

// Vector2 Tests
template <typename T>
void test_vector2_basic()
{
    Vector2Impl<T> v1(1, 2);
    Vector2Impl<T> v2(3, 4);

    EXPECT_NEAR(v1.x, 1, EPSILON<T>);
    EXPECT_NEAR(v1.y, 2, EPSILON<T>);

    auto v3 = v1 + v2;
    EXPECT_NEAR(v3.x, 4, EPSILON<T>);
    EXPECT_NEAR(v3.y, 6, EPSILON<T>);

    auto v4 = v1 * static_cast<T>(2);
    EXPECT_NEAR(v4.x, 2, EPSILON<T>);
    EXPECT_NEAR(v4.y, 4, EPSILON<T>);

    EXPECT_NEAR(v1.Dot(v2), 11, EPSILON<T>);
    EXPECT_NEAR(v1.SquaredLength(), 5, EPSILON<T>);
    EXPECT_NEAR(v1.Length(), std::sqrt(5.0), EPSILON<T>);
}

TEST_F(MathVector2Test, float_Basic) { test_vector2_basic<f32>(); }
TEST_F(MathVector2Test, double_Basic) { test_vector2_basic<f64>(); }

// Vector3 Tests
template <typename T>
void test_vector3_basic()
{
    Vector3Impl<T> v1(1, 0, 0);
    Vector3Impl<T> v2(0, 1, 0);

    auto v3 = v1 ^ v2; // Cross product
    EXPECT_NEAR(v3.x, 0, EPSILON<T>);
    EXPECT_NEAR(v3.y, 0, EPSILON<T>);
    EXPECT_NEAR(v3.z, 1, EPSILON<T>);

    EXPECT_NEAR(v1.Dot(v2), 0, EPSILON<T>);
    EXPECT_NEAR(v1.Length(), 1, EPSILON<T>);

    Vector3Impl<T> v4(1, 2, 2);
    EXPECT_NEAR(v4.Length(), 3, EPSILON<T>);
}

TEST_F(MathVector3Test, float_Basic) { test_vector3_basic<f32>(); }
TEST_F(MathVector3Test, double_Basic) { test_vector3_basic<f64>(); }

// Vector4 Tests
template <typename T>
void test_vector4_basic()
{
    Vector4Impl<T> v1(1, 2, 3, 4);
    EXPECT_NEAR(v1.x, 1, EPSILON<T>);
    EXPECT_NEAR(v1.y, 2, EPSILON<T>);
    EXPECT_NEAR(v1.z, 3, EPSILON<T>);
    EXPECT_NEAR(v1.w, 4, EPSILON<T>);

    Vector4Impl<T> v2(Vector3Impl<T>(1, 2, 3), 5);
    EXPECT_NEAR(v2.w, 5, EPSILON<T>);
}

TEST_F(MathVector4Test, float_Basic) { test_vector4_basic<f32>(); }
TEST_F(MathVector4Test, double_Basic) { test_vector4_basic<f64>(); }

// Quaternion Tests
template <typename T>
void test_quaternion_basic()
{
    QuaternionImpl<T> q1 = QuaternionImpl<T>::Identity();
    EXPECT_NEAR(q1.x, 0, EPSILON<T>);
    EXPECT_NEAR(q1.y, 0, EPSILON<T>);
    EXPECT_NEAR(q1.z, 0, EPSILON<T>);
    EXPECT_NEAR(q1.w, 1, EPSILON<T>);

    // Rotation 90 degrees around Z axis
    Vector3Impl<T> axis(0, 0, 1);
    auto q2 = QuaternionImpl<T>::FromAxisAngle(axis, DegToRad<T>(90.0));

    // q = [axis * sin(theta/2), cos(theta/2)]
    // sin(45) = 0.707106..., cos(45) = 0.707106...
    EXPECT_NEAR(q2.x, 0, EPSILON<T>);
    EXPECT_NEAR(q2.y, 0, EPSILON<T>);
    EXPECT_NEAR(q2.z, std::sin(std::numbers::pi / 4.0), EPSILON<T>);
    EXPECT_NEAR(q2.w, std::cos(std::numbers::pi / 4.0), EPSILON<T>);

    auto fwd = q2.GetForwardVector(); // Forward is +Y (0, 1, 0)
    // After 90 deg around Z, +Y becomes -X (-1, 0, 0)
    EXPECT_NEAR(fwd.x, -1, EPSILON<T>);
    EXPECT_NEAR(fwd.y, 0, EPSILON<T>);
    EXPECT_NEAR(fwd.z, 0, EPSILON<T>);
}

TEST_F(MathQuaternionTest, float_Basic) { test_quaternion_basic<f32>(); }
TEST_F(MathQuaternionTest, double_Basic) { test_quaternion_basic<f64>(); }

template <typename T>
void test_quaternion_axis_vectors()
{
    using Quat = QuaternionImpl<T>;
    using Vec3 = Vector3Impl<T>;

    // (1, 1, 1) 축으로 120도 돌리면 X -> Y -> Z -> X로 축이 순환합니다.
    const Quat cyclic = Quat::FromAxisAngle(Vec3{ 1, 1, 1 }.GetNormalized(), Radian<T>(Degree<T>(120)));
    expect_vector3_near(cyclic.GetRightVector(), Vec3{ 0, 1, 0 }, EPSILON<T> * 100);
    expect_vector3_near(cyclic.GetForwardVector(), Vec3{ 0, 0, 1 }, EPSILON<T> * 100);
    expect_vector3_near(cyclic.GetUpVector(), Vec3{ 1, 0, 0 }, EPSILON<T> * 100);
    expect_matrix_near(
        transform_utility::MakeFromRotation(cyclic),
        Matrix4x4Impl<T>{
            0, 1, 0, 0,
            0, 0, 1, 0,
            1, 0, 0, 0,
            0, 0, 0, 1
        },
        EPSILON<T> * 100
    );

    // 축 벡터는 회전 행렬의 각 행과 같아야 합니다.
    const Quat generic = Quat::FromAxisAngle(
        Vec3{ static_cast<T>(0.3), static_cast<T>(-0.5), static_cast<T>(0.8) }.GetNormalized(),
        Radian<T>(Degree<T>(70))
    );
    const auto m = transform_utility::MakeFromRotation(generic);
    expect_vector3_near(generic.GetRightVector(), matrix_row(m, 0), EPSILON<T> * 100);
    expect_vector3_near(generic.GetForwardVector(), matrix_row(m, 1), EPSILON<T> * 100);
    expect_vector3_near(generic.GetUpVector(), matrix_row(m, 2), EPSILON<T> * 100);
}

TEST_F(MathQuaternionTest, float_AxisVectors) { test_quaternion_axis_vectors<f32>(); }
TEST_F(MathQuaternionTest, double_AxisVectors) { test_quaternion_axis_vectors<f64>(); }

template <typename T>
void test_quaternion_multiplication()
{
    using Quat = QuaternionImpl<T>;
    using Vec3 = Vector3Impl<T>;

    // q1 * q2는 q2를 먼저, q1을 나중에 적용합니다.
    // Pitch를 먼저 적용하면 +X는 그대로 있다가 Yaw로 +Y가 됩니다. 순서가 반대면 +Z가 됩니다.
    const Quat yaw_90 = Quat::FromAxisAngle(Vec3::UnitZ(), Radian<T>(Degree<T>(90)));
    const Quat pitch_90 = Quat::FromAxisAngle(Vec3::UnitX(), Radian<T>(Degree<T>(90)));
    expect_rotated_direction(transform_utility::MakeFromRotation(yaw_90 * pitch_90), Vec3{ 1, 0, 0 }, Vec3{ 0, 1, 0 });

    // 행벡터 방식이라 먼저 적용하는 쪽의 행렬이 왼쪽에 옵니다.
    const Quat q1 = Quat::FromAxisAngle(
        Vec3{ static_cast<T>(0.3), static_cast<T>(-0.5), static_cast<T>(0.8) }.GetNormalized(),
        Radian<T>(Degree<T>(70))
    );
    const Quat q2 = Quat::FromAxisAngle(
        Vec3{ static_cast<T>(-0.6), static_cast<T>(0.2), static_cast<T>(0.4) }.GetNormalized(),
        Radian<T>(Degree<T>(130))
    );
    expect_matrix_near(
        transform_utility::MakeFromRotation(q1 * q2),
        transform_utility::MakeFromRotation(q2) * transform_utility::MakeFromRotation(q1),
        EPSILON<T> * 100
    );

    // operator*=는 operator*와 같은 값을 만들어야 합니다.
    const Quat product = q1 * q2;
    Quat compound = q1;
    compound *= q2;
    EXPECT_NEAR(compound.x, product.x, EPSILON<T>);
    EXPECT_NEAR(compound.y, product.y, EPSILON<T>);
    EXPECT_NEAR(compound.z, product.z, EPSILON<T>);
    EXPECT_NEAR(compound.w, product.w, EPSILON<T>);
}

TEST_F(MathQuaternionTest, float_Multiplication) { test_quaternion_multiplication<f32>(); }
TEST_F(MathQuaternionTest, double_Multiplication) { test_quaternion_multiplication<f64>(); }

// Rotator Tests
template <typename T>
void test_rotator_axis_vectors()
{
    using Rot = RotatorImpl<T>;

    const Rot rotators[] = {
        Rot{ Degree<T>(20), Degree<T>(35), Degree<T>(50) },
        Rot{ Degree<T>(-45), Degree<T>(120), Degree<T>(-160) },
        Rot{ Degree<T>(60), Degree<T>(-70), Degree<T>(10) },
    };

    // 축 벡터는 회전 행렬의 각 행과 같아야 합니다.
    for (const Rot& rotator : rotators)
    {
        SCOPED_TRACE(::testing::Message() << "pitch=" << rotator.pitch.value << " roll=" << rotator.roll.value << " yaw=" << rotator.yaw.value);

        const auto m = transform_utility::MakeFromRotation(rotator);
        expect_vector3_near(rotator.GetRightVector(), matrix_row(m, 0), EPSILON<T> * 100);
        expect_vector3_near(rotator.GetForwardVector(), matrix_row(m, 1), EPSILON<T> * 100);
        expect_vector3_near(rotator.GetUpVector(), matrix_row(m, 2), EPSILON<T> * 100);
    }
}

TEST_F(MathRotatorTest, float_AxisVectors) { test_rotator_axis_vectors<f32>(); }
TEST_F(MathRotatorTest, double_AxisVectors) { test_rotator_axis_vectors<f64>(); }

template <typename T>
void test_rotator_from_quaternion()
{
    using Rot = RotatorImpl<T>;
    using Quat = QuaternionImpl<T>;
    using Vec3 = Vector3Impl<T>;

    // 각도 비교 허용 오차입니다. (단위: 도)
    const T angle_tolerance = EPSILON<T> * 100;

    // 한 축 회전은 그 축의 각도로만 나와야 합니다.
    const Rot from_x = Quat::FromAxisAngle(Vec3::UnitX(), Radian<T>(Degree<T>(30))).ToRotator();
    EXPECT_NEAR(from_x.pitch.value, 30, angle_tolerance);
    EXPECT_NEAR(from_x.roll.value, 0, angle_tolerance);
    EXPECT_NEAR(from_x.yaw.value, 0, angle_tolerance);

    const Rot from_y = Quat::FromAxisAngle(Vec3::UnitY(), Radian<T>(Degree<T>(30))).ToRotator();
    EXPECT_NEAR(from_y.pitch.value, 0, angle_tolerance);
    EXPECT_NEAR(from_y.roll.value, 30, angle_tolerance);
    EXPECT_NEAR(from_y.yaw.value, 0, angle_tolerance);

    const Rot from_z = Quat::FromAxisAngle(Vec3::UnitZ(), Radian<T>(Degree<T>(30))).ToRotator();
    EXPECT_NEAR(from_z.pitch.value, 0, angle_tolerance);
    EXPECT_NEAR(from_z.roll.value, 0, angle_tolerance);
    EXPECT_NEAR(from_z.yaw.value, 30, angle_tolerance);

    // 여러 축을 섞은 회전도 세 각도가 모두 그대로 돌아와야 합니다.
    const Rot rotators[] = {
        Rot{ Degree<T>(20), Degree<T>(35), Degree<T>(50) },
        Rot{ Degree<T>(-45), Degree<T>(120), Degree<T>(-160) },
        Rot{ Degree<T>(60), Degree<T>(-70), Degree<T>(10) },
    };
    for (const Rot& rotator : rotators)
    {
        SCOPED_TRACE(::testing::Message() << "pitch=" << rotator.pitch.value << " roll=" << rotator.roll.value << " yaw=" << rotator.yaw.value);

        const Rot result = rotator.ToQuaternion().ToRotator();
        EXPECT_NEAR(result.pitch.value, rotator.pitch.value, angle_tolerance);
        EXPECT_NEAR(result.roll.value, rotator.roll.value, angle_tolerance);
        EXPECT_NEAR(result.yaw.value, rotator.yaw.value, angle_tolerance);
    }

    // 짐벌 락 경계 근처에서는 Pitch를 ±90도로 고정하지 않고 같은 회전을 유지해야 합니다.
    const Quat near_lock = Rot{ Degree<T>(static_cast<T>(89.5)), Degree<T>(30), Degree<T>(40) }.ToQuaternion();
    expect_same_rotation(near_lock.ToRotator().ToQuaternion(), near_lock, EPSILON<T> * 100);

    // 짐벌 락에서는 Roll을 0으로 두고 남은 회전을 Yaw로 표현합니다.
    // Pitch +90도면 Yaw + Roll, -90도면 Yaw - Roll이 됩니다.
    struct LockCase { T pitch; T expected_yaw; };
    const LockCase lock_cases[] = { { 90, 70 }, { -90, 10 } };
    for (const auto& [pitch, expected_yaw] : lock_cases)
    {
        SCOPED_TRACE(::testing::Message() << "pitch=" << pitch);

        const Quat locked = Rot{ Degree<T>(pitch), Degree<T>(30), Degree<T>(40) }.ToQuaternion();
        const Rot result = locked.ToRotator();
        EXPECT_NEAR(result.pitch.value, pitch, angle_tolerance);
        EXPECT_NEAR(result.roll.value, 0, angle_tolerance);
        EXPECT_NEAR(result.yaw.value, expected_yaw, angle_tolerance);
        expect_same_rotation(result.ToQuaternion(), locked, EPSILON<T> * 100);
    }
}

TEST_F(MathRotatorTest, float_FromQuaternion) { test_rotator_from_quaternion<f32>(); }
TEST_F(MathRotatorTest, double_FromQuaternion) { test_rotator_from_quaternion<f64>(); }



template <typename T>
void test_matrix_creation_and_zero()
{
    Matrix4x4Impl<T> mat{};
    for (int i = 0; i < 4; ++i)
    {
        for (int j = 0; j < 4; ++j)
        {
            EXPECT_NEAR((mat[i, j]), T{0}, EPSILON<T>);
        }
    }

    Matrix4x4Impl<T> zero_mat = Matrix4x4Impl<T>::Zero();
    for (int i = 0; i < 4; ++i)
    {
        for (int j = 0; j < 4; ++j)
        {
            EXPECT_NEAR((zero_mat[i, j]), T{0}, EPSILON<T>);
        }
    }
}

TEST_F(MathMatrix4x4Test, float_CreationAndZero)
{
    test_matrix_creation_and_zero<f32>();
}

TEST_F(MathMatrix4x4Test, double_CreationAndZero)
{
    test_matrix_creation_and_zero<f64>();
}

template <typename T>
void test_matrix_variadic_constructor()
{
    Matrix4x4Impl<T> mat(
        static_cast<T>(1.0), static_cast<T>(2.0), static_cast<T>(3.0), static_cast<T>(4.0),
        static_cast<T>(5.0), static_cast<T>(6.0), static_cast<T>(7.0), static_cast<T>(8.0),
        static_cast<T>(9.0), static_cast<T>(10.0), static_cast<T>(11.0), static_cast<T>(12.0),
        static_cast<T>(13.0), static_cast<T>(14.0), static_cast<T>(15.0), static_cast<T>(16.0)
    );

    EXPECT_NEAR((mat[0, 0]), static_cast<T>(1.0), EPSILON<T>);
    EXPECT_NEAR((mat[0, 1]), static_cast<T>(2.0), EPSILON<T>);
    EXPECT_NEAR((mat[3, 3]), static_cast<T>(16.0), EPSILON<T>);
    EXPECT_NEAR((mat[1, 2]), static_cast<T>(7.0), EPSILON<T>);
}

TEST_F(MathMatrix4x4Test, float_VariadicConstructor)
{
    test_matrix_variadic_constructor<f32>();
}

TEST_F(MathMatrix4x4Test, double_VariadicConstructor)
{
    test_matrix_variadic_constructor<f64>();
}

template <typename T>
void test_matrix_identity_matrix()
{
    Matrix4x4Impl<T> identity_mat = Matrix4x4Impl<T>::Identity();
    for (int i = 0; i < 4; ++i)
    {
        for (int j = 0; j < 4; ++j)
        {
            if (i == j)
            {
                EXPECT_NEAR((identity_mat[i, j]), static_cast<T>(1.0), EPSILON<T>);
            }
            else
            {
                EXPECT_NEAR((identity_mat[i, j]), static_cast<T>(0.0), EPSILON<T>);
            }
        }
    }
}

TEST_F(MathMatrix4x4Test, float_IdentityMatrix)
{
    test_matrix_identity_matrix<f32>();
}

TEST_F(MathMatrix4x4Test, double_IdentityMatrix)
{
    test_matrix_identity_matrix<f64>();
}

template <typename T>
void test_matrix_transpose()
{
    Matrix4x4Impl<T> mat(
        static_cast<T>(1.0), static_cast<T>(2.0), static_cast<T>(3.0), static_cast<T>(4.0),
        static_cast<T>(5.0), static_cast<T>(6.0), static_cast<T>(7.0), static_cast<T>(8.0),
        static_cast<T>(9.0), static_cast<T>(10.0), static_cast<T>(11.0), static_cast<T>(12.0),
        static_cast<T>(13.0), static_cast<T>(14.0), static_cast<T>(15.0), static_cast<T>(16.0)
    );

    Matrix4x4Impl<T> transposed_mat = mat.Transpose();

    EXPECT_NEAR((transposed_mat[0, 0]), static_cast<T>(1.0), EPSILON<T>);
    EXPECT_NEAR((transposed_mat[0, 1]), static_cast<T>(5.0), EPSILON<T>);
    EXPECT_NEAR((transposed_mat[1, 0]), static_cast<T>(2.0), EPSILON<T>);
    EXPECT_NEAR((transposed_mat[3, 2]), static_cast<T>(12.0), EPSILON<T>);

    EXPECT_NEAR((transposed_mat[2, 3]), static_cast<T>(15.0), EPSILON<T>);
}

TEST_F(MathMatrix4x4Test, float_Transpose)
{
    test_matrix_transpose<f32>();
}

TEST_F(MathMatrix4x4Test, double_Transpose)
{
    test_matrix_transpose<f64>();
}

template <typename T>
void test_matrix_addition()
{
    Matrix4x4Impl<T> mat1(
        static_cast<T>(1.0), static_cast<T>(2.0), static_cast<T>(3.0), static_cast<T>(4.0),
        static_cast<T>(5.0), static_cast<T>(6.0), static_cast<T>(7.0), static_cast<T>(8.0),
        static_cast<T>(9.0), static_cast<T>(10.0), static_cast<T>(11.0), static_cast<T>(12.0),
        static_cast<T>(13.0), static_cast<T>(14.0), static_cast<T>(15.0), static_cast<T>(16.0)
    );

    Matrix4x4Impl<T> mat2(
        static_cast<T>(1.0), static_cast<T>(1.0), static_cast<T>(1.0), static_cast<T>(1.0),
        static_cast<T>(1.0), static_cast<T>(1.0), static_cast<T>(1.0), static_cast<T>(1.0),
        static_cast<T>(1.0), static_cast<T>(1.0), static_cast<T>(1.0), static_cast<T>(1.0),
        static_cast<T>(1.0), static_cast<T>(1.0), static_cast<T>(1.0), static_cast<T>(1.0)
    );

    Matrix4x4Impl<T> result = mat1 + mat2;

    EXPECT_NEAR((result[0, 0]), static_cast<T>(2.0), EPSILON<T>);
    EXPECT_NEAR((result[0, 1]), static_cast<T>(3.0), EPSILON<T>);
    EXPECT_NEAR((result[3, 3]), static_cast<T>(17.0), EPSILON<T>);

    mat1 += mat2;
    EXPECT_NEAR((mat1[0, 0]), static_cast<T>(2.0), EPSILON<T>);
    EXPECT_NEAR((mat1[0, 1]), static_cast<T>(3.0), EPSILON<T>);
    EXPECT_NEAR((mat1[3, 3]), static_cast<T>(17.0), EPSILON<T>);
}

TEST_F(MathMatrix4x4Test, float_Addition)
{
    test_matrix_addition<f32>();
}

TEST_F(MathMatrix4x4Test, double_Addition)
{
    test_matrix_addition<f64>();
}

template <typename T>
void test_matrix_scalar_multiplication()
{
    Matrix4x4Impl<T> mat(
        static_cast<T>(1.0), static_cast<T>(2.0), static_cast<T>(3.0), static_cast<T>(4.0),
        static_cast<T>(5.0), static_cast<T>(6.0), static_cast<T>(7.0), static_cast<T>(8.0),
        static_cast<T>(9.0), static_cast<T>(10.0), static_cast<T>(11.0), static_cast<T>(12.0),
        static_cast<T>(13.0), static_cast<T>(14.0), static_cast<T>(15.0), static_cast<T>(16.0)
    );

    Matrix4x4Impl<T> result = mat * static_cast<T>(2.0);

    EXPECT_NEAR((result[0, 0]), static_cast<T>(2.0), EPSILON<T>);
    EXPECT_NEAR((result[0, 1]), static_cast<T>(4.0), EPSILON<T>);
    EXPECT_NEAR((result[3, 3]), static_cast<T>(32.0), EPSILON<T>);

    mat *= static_cast<T>(0.5);
    EXPECT_NEAR((mat[0, 0]), static_cast<T>(0.5), EPSILON<T>);
    EXPECT_NEAR((mat[0, 1]), static_cast<T>(1.0), EPSILON<T>);
    EXPECT_NEAR((mat[3, 3]), static_cast<T>(8.0), EPSILON<T>);
}

TEST_F(MathMatrix4x4Test, float_ScalarMultiplication)
{
    test_matrix_scalar_multiplication<f32>();
}

TEST_F(MathMatrix4x4Test, double_ScalarMultiplication)
{
    test_matrix_scalar_multiplication<f64>();
}

template <typename T>
void test_matrix_multiplication()
{
    // 서로 교환되지 않는 두 행렬이라 곱 순서가 바뀌면 결과가 달라집니다.
    constexpr Matrix4x4Impl<T> lhs{
        1, 2, 0, 1,
        0, 1, 3, 0,
        2, 0, 1, 0,
        1, 1, 0, 1
    };
    constexpr Matrix4x4Impl<T> rhs{
        1, 2, 3, 4,
        5, 6, 7, 8,
        9, 10, 11, 12,
        13, 14, 15, 16
    };
    constexpr Matrix4x4Impl<T> expected{
        24, 28, 32, 36,
        32, 36, 40, 44,
        11, 14, 17, 20,
        19, 22, 25, 28
    };

    // 런타임에는 SIMD 경로로 계산합니다.
    expect_matrix_near(lhs * rhs, expected, EPSILON<T>);

    Matrix4x4Impl<T> compound = lhs;
    compound *= rhs;
    expect_matrix_near(compound, expected, EPSILON<T>);

    // 상수 평가에서는 if consteval 분기의 루프로 계산합니다.
    constexpr Matrix4x4Impl<T> constant_result = lhs * rhs;
    expect_matrix_near(constant_result, expected, EPSILON<T>);
}

TEST_F(MathMatrix4x4Test, float_MatrixMultiplication)
{
    test_matrix_multiplication<f32>();
}

TEST_F(MathMatrix4x4Test, double_MatrixMultiplication)
{
    test_matrix_multiplication<f64>();
}

template <typename T>
void test_matrix_vector4_multiplication()
{
    Matrix4x4Impl<T> mat(
        static_cast<T>(1.0), static_cast<T>(0.0), static_cast<T>(0.0), static_cast<T>(0.0),
        static_cast<T>(0.0), static_cast<T>(1.0), static_cast<T>(0.0), static_cast<T>(0.0),
        static_cast<T>(0.0), static_cast<T>(0.0), static_cast<T>(1.0), static_cast<T>(0.0),
        static_cast<T>(0.0), static_cast<T>(0.0), static_cast<T>(0.0), static_cast<T>(1.0)
    );

    Vector4Impl<T> vec(static_cast<T>(10.0), static_cast<T>(20.0), static_cast<T>(30.0), static_cast<T>(1.0));

    Vector4Impl<T> result = vec * mat;

    EXPECT_NEAR((result[0]), static_cast<T>(10.0), EPSILON<T>);
    EXPECT_NEAR((result[1]), static_cast<T>(20.0), EPSILON<T>);
    EXPECT_NEAR((result[2]), static_cast<T>(30.0), EPSILON<T>);
    EXPECT_NEAR((result[3]), static_cast<T>(1.0), EPSILON<T>);

    Matrix4x4Impl<T> translation_mat(
        static_cast<T>(1.0), static_cast<T>(0.0), static_cast<T>(0.0), static_cast<T>(0.0),
        static_cast<T>(0.0), static_cast<T>(1.0), static_cast<T>(0.0), static_cast<T>(0.0),
        static_cast<T>(0.0), static_cast<T>(0.0), static_cast<T>(1.0), static_cast<T>(0.0),
        static_cast<T>(100.0), static_cast<T>(200.0), static_cast<T>(300.0), static_cast<T>(1.0)
    );

    Vector4Impl<T> vec_to_translate(static_cast<T>(1.0), static_cast<T>(2.0), static_cast<T>(3.0), static_cast<T>(1.0));
    Vector4Impl<T> translated_vec = vec_to_translate * translation_mat;

    EXPECT_NEAR((translated_vec[0]), static_cast<T>(1.0) + static_cast<T>(100.0), EPSILON<T>);
    EXPECT_NEAR((translated_vec[1]), static_cast<T>(2.0) + static_cast<T>(200.0), EPSILON<T>);
    EXPECT_NEAR((translated_vec[2]), static_cast<T>(3.0) + static_cast<T>(300.0), EPSILON<T>);
    EXPECT_NEAR((translated_vec[3]), static_cast<T>(1.0), EPSILON<T>);
}

TEST_F(MathMatrix4x4Test, float_Vector4Multiplication)
{
    test_matrix_vector4_multiplication<f32>();
}

TEST_F(MathMatrix4x4Test, double_Vector4Multiplication)
{
    test_matrix_vector4_multiplication<f64>();
}

template <typename T>
void test_matrix_inverse()
{
    Matrix4x4Impl<T> identity_mat = Matrix4x4Impl<T>::Identity();
    Matrix4x4Impl<T> inverse_identity = identity_mat.Inverse();

    for (int i = 0; i < 4; ++i)
    {
        for (int j = 0; j < 4; ++j)
        {
            if (i == j)
            {
                EXPECT_NEAR((inverse_identity[i, j]), static_cast<T>(1.0), EPSILON<T>);
            }
            else
            {
                EXPECT_NEAR((inverse_identity[i, j]), static_cast<T>(0.0), EPSILON<T>);
            }
        }
    }

    Matrix4x4Impl<T> product = identity_mat * inverse_identity;
    for (int i = 0; i < 4; ++i)
    {
        for (int j = 0; j < 4; ++j)
        {
            if (i == j)
            {
                EXPECT_NEAR((product[i, j]), static_cast<T>(1.0), EPSILON<T>);
            }
            else
            {
                EXPECT_NEAR((product[i, j]), static_cast<T>(0.0), EPSILON<T>);
            }
        }
    }

    // 이동 행과 마지막 열까지 모든 값이 0이 아닌 일반 행렬입니다.
    // 행렬식이 1이라 역행렬이 정수로 나와 float에서도 오차 없이 비교할 수 있습니다.
    Matrix4x4Impl<T> mat_to_inverse(
        1, 2, 1, 3,
        2, 5, 4, 7,
        1, 5, 8, 8,
        2, 5, 6, 12
    );
    Matrix4x4Impl<T> expected_inverse(
        90, -46, 17, -7,
        -42, 22, -8, 3,
        25, -13, 5, -2,
        -10, 5, -2, 1
    );

    Matrix4x4Impl<T> calculated_inverse = mat_to_inverse.Inverse();

    for (int i = 0; i < 4; ++i)
    {
        for (int j = 0; j < 4; ++j)
        {
            EXPECT_NEAR((calculated_inverse[i, j]), (expected_inverse[i, j]), EPSILON<T>);
        }
    }

    product = mat_to_inverse * calculated_inverse;
    for (int i = 0; i < 4; ++i)
    {
        for (int j = 0; j < 4; ++j)
        {
            if (i == j)
            {
                EXPECT_NEAR((product[i, j]), static_cast<T>(1.0), EPSILON<T>);
            }
            else
            {
                EXPECT_NEAR((product[i, j]), static_cast<T>(0.0), EPSILON<T>);
            }
        }
    }
}

TEST_F(MathMatrix4x4Test, float_Inverse)
{
    test_matrix_inverse<f32>();
}

TEST_F(MathMatrix4x4Test, double_Inverse)
{
    test_matrix_inverse<f64>();
}

template <typename T>
void test_matrix_inverse_singular()
{
    // 스케일이 0인 행렬은 역행렬이 없으므로 NaN·무한대 대신 단위 행렬을 돌려줘야 합니다.
    const auto singular = transform_utility::MakeFromScale(Vector3Impl<T>{ 0, 1, 1 });
    expect_matrix_near(singular.Inverse(), Matrix4x4Impl<T>::Identity(), EPSILON<T>);
}

TEST_F(MathMatrix4x4Test, float_InverseSingular) { test_matrix_inverse_singular<f32>(); }
TEST_F(MathMatrix4x4Test, double_InverseSingular) { test_matrix_inverse_singular<f64>(); }

// -- Decompose Tests --

template <typename T>
void test_decompose_scale_negative()
{
    using Vec3 = Vector3Impl<T>;

    // X축 미러링 (음수 스케일)
    const Vec3 expected_scale{ static_cast<T>(-1), static_cast<T>(2), static_cast<T>(3) };
    const auto model = transform_utility::MakeFromScale(expected_scale);
    const Vec3 result = transform_utility::DecomposeScale(model);

    // X축이 음수로 감지되어야 함
    EXPECT_NEAR(result.x, expected_scale.x, EPSILON<T>);
    EXPECT_NEAR(result.y, expected_scale.y, EPSILON<T>);
    EXPECT_NEAR(result.z, expected_scale.z, EPSILON<T>);
}

TEST_F(MathMatrix4x4Test, float_DecomposeScaleNegative) { test_decompose_scale_negative<f32>(); }
TEST_F(MathMatrix4x4Test, double_DecomposeScaleNegative) { test_decompose_scale_negative<f64>(); }

template <typename T>
void test_decompose_rotation_all_branches()
{
    using Quat = QuaternionImpl<T>;
    using Vec3 = Vector3Impl<T>;

    // trace > 0인 경우와, trace <= 0이면서 X·Y·Z 대각 성분이 각각 가장 큰 경우입니다.
    struct Case { Vec3 axis; T degrees; };
    const Case cases[] = {
        { Vec3{ static_cast<T>(0.3), static_cast<T>(0.4), static_cast<T>(0.86) }, 50 },
        { Vec3{ static_cast<T>(0.9), static_cast<T>(0.3), static_cast<T>(0.2) }, 160 },
        { Vec3{ static_cast<T>(0.3), static_cast<T>(0.9), static_cast<T>(0.2) }, 160 },
        { Vec3{ static_cast<T>(0.2), static_cast<T>(0.3), static_cast<T>(0.9) }, 160 },
    };

    for (const auto& [axis, degrees] : cases)
    {
        SCOPED_TRACE(::testing::Message() << "axis=(" << axis.x << ", " << axis.y << ", " << axis.z << ") degrees=" << degrees);

        const Quat expected = Quat::FromAxisAngle(axis.GetNormalized(), Radian<T>(Degree<T>(degrees)));
        const Quat result = transform_utility::DecomposeRotation(transform_utility::MakeFromRotation(expected));
        expect_same_rotation(result, expected, EPSILON<T> * 100);
    }
}

TEST_F(MathMatrix4x4Test, float_DecomposeRotationAllBranches) { test_decompose_rotation_all_branches<f32>(); }
TEST_F(MathMatrix4x4Test, double_DecomposeRotationAllBranches) { test_decompose_rotation_all_branches<f64>(); }

template <typename T>
void test_decompose_mirrored_model_matrix()
{
    using Vec3 = Vector3Impl<T>;
    using Quat = QuaternionImpl<T>;

    const Vec3 position{ 5, -3, 7 };
    const Quat rotation = Quat::FromAxisAngle(
        Vec3{ static_cast<T>(0.3), static_cast<T>(0.9), static_cast<T>(0.2) }.GetNormalized(),
        Radian<T>(Degree<T>(160))
    );

    // DecomposeScale은 미러링 부호를 X에 두므로, X축 미러링이면 회전이 그대로 나와야 합니다.
    {
        const Vec3 scale{ -2, 3, 4 };
        const auto model = transform_utility::MakeModelMatrix(position, rotation, scale);
        expect_vector3_near(transform_utility::DecomposeScale(model), scale, EPSILON<T> * 100);
        expect_same_rotation(transform_utility::DecomposeRotation(model), rotation, EPSILON<T> * 100);
    }

    // 다른 축의 미러링은 부호가 X로 옮겨 가지만, 분해한 값으로 다시 만든 행렬은 원래 행렬과 같아야 합니다.
    {
        const Vec3 scale{ 2, -3, 4 };
        const auto model = transform_utility::MakeModelMatrix(position, rotation, scale);
        const auto rebuilt = transform_utility::MakeModelMatrix(
            transform_utility::DecomposeTranslation(model),
            transform_utility::DecomposeRotation(model),
            transform_utility::DecomposeScale(model)
        );
        expect_matrix_near(rebuilt, model, EPSILON<T> * 100);
    }
}

TEST_F(MathMatrix4x4Test, float_DecomposeMirroredModelMatrix) { test_decompose_mirrored_model_matrix<f32>(); }
TEST_F(MathMatrix4x4Test, double_DecomposeMirroredModelMatrix) { test_decompose_mirrored_model_matrix<f64>(); }

template <typename T>
void test_decompose_model_matrix_roundtrip()
{
    using Vec3 = Vector3Impl<T>;
    using Quat = QuaternionImpl<T>;

    // 임의의 TRS 조합
    const Vec3 expected_pos{ static_cast<T>(5), static_cast<T>(-3), static_cast<T>(7) };
    const Vec3 expected_scale{ static_cast<T>(2), static_cast<T>(0.5), static_cast<T>(1.5) };
    // 30 degree rotation around Y axis
    const T half_angle = static_cast<T>(0.261799388); // PI/12
    const Quat expected_rot{
        0,
        Sin(Radian<T>{half_angle}),
        0,
        Cos(Radian<T>{half_angle})
    };

    const auto model = transform_utility::MakeModelMatrix(expected_pos, expected_rot, expected_scale);

    const Vec3 result_pos = transform_utility::DecomposeTranslation(model);
    const Vec3 result_scale = transform_utility::DecomposeScale(model);
    const Quat result_rot = transform_utility::DecomposeRotation(model);

    // Translation
    EXPECT_NEAR(result_pos.x, expected_pos.x, EPSILON<T> * 100);
    EXPECT_NEAR(result_pos.y, expected_pos.y, EPSILON<T> * 100);
    EXPECT_NEAR(result_pos.z, expected_pos.z, EPSILON<T> * 100);

    // Scale
    EXPECT_NEAR(result_scale.x, expected_scale.x, EPSILON<T> * 100);
    EXPECT_NEAR(result_scale.y, expected_scale.y, EPSILON<T> * 100);
    EXPECT_NEAR(result_scale.z, expected_scale.z, EPSILON<T> * 100);

    // Rotation (부호 불변성 고려)
    const T sign = (result_rot.w * expected_rot.w >= 0) ? static_cast<T>(1) : static_cast<T>(-1);
    EXPECT_NEAR(result_rot.x * sign, expected_rot.x, EPSILON<T> * 100);
    EXPECT_NEAR(result_rot.y * sign, expected_rot.y, EPSILON<T> * 100);
    EXPECT_NEAR(result_rot.z * sign, expected_rot.z, EPSILON<T> * 100);
    EXPECT_NEAR(result_rot.w * sign, expected_rot.w, EPSILON<T> * 100);
}

TEST_F(MathMatrix4x4Test, float_DecomposeModelMatrixRoundtrip) { test_decompose_model_matrix_roundtrip<f32>(); }
TEST_F(MathMatrix4x4Test, double_DecomposeModelMatrixRoundtrip) { test_decompose_model_matrix_roundtrip<f64>(); }

template <typename T>
void test_make_from_rotation_order()
{
    using Rot = RotatorImpl<T>;
    using Vec3 = Vector3Impl<T>;

    const T cos30 = static_cast<T>(0.86602540378443864676);
    const T sin30 = static_cast<T>(0.5);

    // Roll은 자기 앞축 기준이므로 forward를 바꾸지 않습니다.
    const auto yaw_roll = transform_utility::MakeFromRotation(Rot{ Degree<T>(0), Degree<T>(30), Degree<T>(90) });
    expect_rotated_direction(yaw_roll, Vec3{ 0, 1, 0 }, Vec3{ -1, 0, 0 });
    expect_rotated_direction(yaw_roll, Vec3{ 1, 0, 0 }, Vec3{ 0, cos30, -sin30 });
    expect_rotated_direction(yaw_roll, Vec3{ 0, 0, 1 }, Vec3{ 0, sin30, cos30 });

    // Pitch로 들어 올린 뒤 월드 Z 기준으로 Yaw를 적용합니다.
    const auto yaw_pitch = transform_utility::MakeFromRotation(Rot{ Degree<T>(30), Degree<T>(0), Degree<T>(90) });
    expect_rotated_direction(yaw_pitch, Vec3{ 0, 1, 0 }, Vec3{ -cos30, 0, sin30 });

    // 0도·90도가 아니라 sin·cos 항이 모두 남는 각도입니다.
    // 기대값은 Roll(Y) -> Pitch(X) -> Yaw(Z) 순서로 축마다 따로 회전시켜 계산한 값입니다.
    const auto generic = transform_utility::MakeFromRotation(Rot{ Degree<T>(25), Degree<T>(40), Degree<T>(65) });
    expect_rotated_direction(generic, Vec3{ 0, 1, 0 }, Vec3{
        static_cast<T>(-0.82139380484326963),
        static_cast<T>(0.38302222155948906),
        static_cast<T>(0.42261826174069944)
    });
    expect_rotated_direction(generic, Vec3{ 1, 0, 0 }, Vec3{
        static_cast<T>(0.077542432714012635),
        static_cast<T>(0.80907789327488611),
        static_cast<T>(-0.58256341606958528)
    });
    expect_rotated_direction(generic, Vec3{ 0, 0, 1 }, Vec3{
        static_cast<T>(0.56506582669091698),
        static_cast<T>(0.44574313276314825),
        static_cast<T>(0.69427204401488385)
    });
}

TEST_F(MathMatrix4x4Test, float_MakeFromRotationOrder) { test_make_from_rotation_order<f32>(); }
TEST_F(MathMatrix4x4Test, double_MakeFromRotationOrder) { test_make_from_rotation_order<f64>(); }

template <typename T>
void test_make_from_rotation_matches_quaternion()
{
    using Rot = RotatorImpl<T>;

    const Rot rotators[] = {
        Rot{ Degree<T>(0), Degree<T>(30), Degree<T>(90) },
        Rot{ Degree<T>(30), Degree<T>(0), Degree<T>(90) },
        Rot{ Degree<T>(20), Degree<T>(35), Degree<T>(50) },
        Rot{ Degree<T>(-45), Degree<T>(120), Degree<T>(-160) },
    };

    for (const Rot& rotator : rotators)
    {
        SCOPED_TRACE(::testing::Message() << "pitch=" << rotator.pitch.value << " roll=" << rotator.roll.value << " yaw=" << rotator.yaw.value);

        expect_matrix_near(
            transform_utility::MakeFromRotation(rotator),
            transform_utility::MakeFromRotation(rotator.ToQuaternion()),
            EPSILON<T> * 100
        );
    }
}

TEST_F(MathMatrix4x4Test, float_MakeFromRotationMatchesQuaternion) { test_make_from_rotation_matches_quaternion<f32>(); }
TEST_F(MathMatrix4x4Test, double_MakeFromRotationMatchesQuaternion) { test_make_from_rotation_matches_quaternion<f64>(); }

template <typename T>
void test_make_view_matrix()
{
    using Rot = RotatorImpl<T>;
    using Vec3 = Vector3Impl<T>;

    // 카메라 공간은 오른쪽 +X, 위 +Y이고 카메라는 -Z 방향을 봅니다.
    const Vec3 eye{ 1, 2, 3 };
    const Rot camera{ Degree<T>(-30), Degree<T>(0), Degree<T>(50) };
    const Vec3 forward = camera.GetForwardVector();
    const auto view = transform_utility::MakeViewMatrix(eye, eye + forward, Vec3::Up());

    expect_vector3_near(view.TransformPoint(eye), Vec3{ 0, 0, 0 }, EPSILON<T> * 100);
    expect_vector3_near(view.TransformPoint(eye + forward * static_cast<T>(5)), Vec3{ 0, 0, -5 }, EPSILON<T> * 100);
    expect_vector3_near(view.TransformPoint(eye + camera.GetRightVector()), Vec3{ 1, 0, 0 }, EPSILON<T> * 100);
    expect_vector3_near(view.TransformPoint(eye + camera.GetUpVector()), Vec3{ 0, 1, 0 }, EPSILON<T> * 100);
}

TEST_F(MathMatrix4x4Test, float_MakeViewMatrix) { test_make_view_matrix<f32>(); }
TEST_F(MathMatrix4x4Test, double_MakeViewMatrix) { test_make_view_matrix<f64>(); }

template <typename T>
void test_make_perspective_matrix()
{
    using Vec4 = Vector4Impl<T>;

    const T near_plane = static_cast<T>(0.5);
    const T far_plane = 100;
    const auto projection = transform_utility::MakePerspectiveMatrix(Radian<T>(Degree<T>(90)), static_cast<T>(2), near_plane, far_plane);

    // 카메라 공간의 점을 클립 공간으로 옮긴 뒤 w로 나눠 NDC를 구합니다.
    const auto to_ndc = [&projection](T x, T y, T z)
    {
        const Vec4 clip = Vec4{ x, y, z, 1 } * projection;
        return Vector3Impl<T>{ clip.x / clip.w, clip.y / clip.w, clip.z / clip.w };
    };

    // 깊이는 near가 0, far가 1입니다.
    EXPECT_NEAR(to_ndc(0, 0, -near_plane).z, 0, EPSILON<T> * 100);
    EXPECT_NEAR(to_ndc(0, 0, -far_plane).z, 1, EPSILON<T> * 100);

    // FOV 90도, 종횡비 2라서 거리 10에서 화면 위쪽 끝은 y = 10, 오른쪽 끝은 x = 20입니다.
    EXPECT_NEAR(to_ndc(0, 10, -10).y, 1, EPSILON<T> * 100);
    EXPECT_NEAR(to_ndc(20, 0, -10).x, 1, EPSILON<T> * 100);
}

TEST_F(MathMatrix4x4Test, float_MakePerspectiveMatrix) { test_make_perspective_matrix<f32>(); }
TEST_F(MathMatrix4x4Test, double_MakePerspectiveMatrix) { test_make_perspective_matrix<f64>(); }

template <typename T>
void test_make_orthographic_matrix()
{
    using Vec3 = Vector3Impl<T>;
    using Vec4 = Vector4Impl<T>;

    // 원점 대칭이 아닌 범위에서도 경계가 NDC -1, 1과 깊이 0, 1로 가야 합니다.
    const auto projection = transform_utility::MakeOrthographicMatrix<T>(-4, 6, -2, 3, 1, 11);
    expect_vector3_near(Vec3{ Vec4{ 6, 3, -11, 1 } * projection }, Vec3{ 1, 1, 1 }, EPSILON<T> * 100);
    expect_vector3_near(Vec3{ Vec4{ -4, -2, -1, 1 } * projection }, Vec3{ -1, -1, 0 }, EPSILON<T> * 100);

    // 폭·높이를 받는 버전은 원점 대칭 범위입니다.
    const auto centered = transform_utility::MakeOrthographicMatrix<T>(8, 4, 1, 11);
    expect_vector3_near(Vec3{ Vec4{ 4, 2, -1, 1 } * centered }, Vec3{ 1, 1, 0 }, EPSILON<T> * 100);
    expect_vector3_near(Vec3{ Vec4{ -4, -2, -11, 1 } * centered }, Vec3{ -1, -1, 1 }, EPSILON<T> * 100);
}

TEST_F(MathMatrix4x4Test, float_MakeOrthographicMatrix) { test_make_orthographic_matrix<f32>(); }
TEST_F(MathMatrix4x4Test, double_MakeOrthographicMatrix) { test_make_orthographic_matrix<f64>(); }

// AABB Tests
class MathAABBTest : public ::testing::Test{};

template <typename T>
void test_aabb_construction_and_properties()
{
    using Vec3Type = Vector3Impl<T>;
    using AABBType = AABBImpl<T>;

    // Default Constructor (Invalid AABB)
    AABBType invalid_aabb;
    EXPECT_FALSE(invalid_aabb.IsValid());

    // From Min/Max
    Vec3Type min(-1, -1, -1);
    Vec3Type max(1, 1, 1);
    AABBType aabb(min, max);

    EXPECT_TRUE(aabb.IsValid());
    EXPECT_NEAR(aabb.min.x, -1, EPSILON<T>);
    EXPECT_NEAR(aabb.max.x, 1, EPSILON<T>);

    // From Center/Extent
    Vec3Type center(0, 0, 0);
    Vec3Type extent(1, 1, 1);
    AABBType aabb_from_center = AABBType::FromCenterExtent(center, extent);

    EXPECT_NEAR(aabb_from_center.min.x, -1, EPSILON<T>);
    EXPECT_NEAR(aabb_from_center.max.x, 1, EPSILON<T>);
    EXPECT_NEAR(aabb_from_center.GetCenter().x, 0, EPSILON<T>);
    EXPECT_NEAR(aabb_from_center.GetExtent().x, 1, EPSILON<T>);
    EXPECT_NEAR(aabb_from_center.GetSize().x, 2, EPSILON<T>);
}

TEST_F(MathAABBTest, float_ConstructionAndProperties) { test_aabb_construction_and_properties<f32>(); }
TEST_F(MathAABBTest, double_ConstructionAndProperties) { test_aabb_construction_and_properties<f64>(); }

template <typename T>
void test_aabb_expansion()
{
    using Vec3Type = Vector3Impl<T>;
    using AABBType = AABBImpl<T>;

    AABBType aabb(Vec3Type(0, 0, 0), Vec3Type(1, 1, 1));

    // Expand by point
    aabb.Expand(Vec3Type(2, 2, 2));
    EXPECT_NEAR(aabb.max.x, 2, EPSILON<T>);
    EXPECT_NEAR(aabb.max.y, 2, EPSILON<T>);

    aabb.Expand(Vec3Type(-1, -1, -1));
    EXPECT_NEAR(aabb.min.x, -1, EPSILON<T>);

    // Expand by another AABB
    AABBType other(Vec3Type(3, 3, 3), Vec3Type(4, 4, 4));
    aabb.Expand(other);

    EXPECT_NEAR(aabb.max.x, 4, EPSILON<T>);
}

TEST_F(MathAABBTest, float_Expansion) { test_aabb_expansion<f32>(); }
TEST_F(MathAABBTest, double_Expansion) { test_aabb_expansion<f64>(); }

template <typename T>
void test_aabb_containment_intersection()
{
    using Vec3Type = Vector3Impl<T>;
    using AABBType = AABBImpl<T>;

    AABBType aabb(Vec3Type(-1, -1, -1), Vec3Type(1, 1, 1));

    // Contains Point
    EXPECT_TRUE(aabb.Contains(Vec3Type(0, 0, 0)));
    EXPECT_TRUE(aabb.Contains(Vec3Type(1, 1, 1))); // Inclusive
    EXPECT_FALSE(aabb.Contains(Vec3Type(2, 0, 0)));

    // Intersects AABB
    AABBType overlapping(Vec3Type(0, 0, 0), Vec3Type(2, 2, 2));
    EXPECT_TRUE(aabb.Intersects(overlapping));

    AABBType non_overlapping(Vec3Type(2, 0, 0), Vec3Type(3, 0, 0)); // Starts at 2, aabb ends at 1
    EXPECT_FALSE(aabb.Intersects(non_overlapping));
}

TEST_F(MathAABBTest, float_ContainmentIntersection) { test_aabb_containment_intersection<f32>(); }
TEST_F(MathAABBTest, double_ContainmentIntersection) { test_aabb_containment_intersection<f64>(); }


// Color & LinearColor Tests
class MathColorTest : public ::testing::Test{};

TEST_F(MathColorTest, Color_ConstructionAndConversion)
{
    // Color Construction
    Color red(255, 0, 0, 255);
    EXPECT_EQ(red.r, 255);
    EXPECT_EQ(red.g, 0);
    EXPECT_EQ(red.b, 0);
    EXPECT_EQ(red.a, 255);

    // From packed integer
    // u32 packed_red_argb = 0xFFFF0000; // A=FF, R=FF, G=00, B=00 (ARGB)
    // Note: Color::ToPackedARGB() does (a << 24) | (r << 16)...
    // So constructor from u32 assumes 0xRRGGBBAA as per comment?
    // Let's check implementation:
    // Color(u32 rgba) : r((rgba >> 24) & 0xFF), ...
    // So 0xFF0000FF would be Red in RGBA
    Color red_from_packed(0xFF0000FF);
    EXPECT_EQ(red_from_packed.r, 255);
    EXPECT_EQ(red_from_packed.g, 0);
    EXPECT_EQ(red_from_packed.b, 0);
    EXPECT_EQ(red_from_packed.a, 255);

    // Check Packing
    EXPECT_EQ(red_from_packed.ToPackedRGBA(), 0xFF0000FF);
    EXPECT_EQ(red_from_packed.ToPackedARGB(), 0xFFFF0000);
}

TEST_F(MathColorTest, LinearColor_Basic)
{
    LinearColor lc(1.0f, 0.5f, 0.0f, 1.0f);

    // Arithmetic
    LinearColor lc2(0.0f, 0.5f, 1.0f, 0.0f);
    auto sum = lc + lc2;
    EXPECT_FLOAT_EQ(sum.r, 1.0f);
    EXPECT_FLOAT_EQ(sum.g, 1.0f);
    EXPECT_FLOAT_EQ(sum.b, 1.0f);
    EXPECT_FLOAT_EQ(sum.a, 1.0f);

    // Clamping
    LinearColor large(2.0f, -1.0f, 0.5f, 1.0f);
    large.Clamp();
    EXPECT_FLOAT_EQ(large.r, 1.0f);
    EXPECT_FLOAT_EQ(large.g, 0.0f);
}

TEST_F(MathColorTest, Color_Linear_Conversion)
{
    // sRGB <-> Linear
    // 0.5 linear is approx 0.73535 sRGB (188/255)

    LinearColor linear_gray(0.5f, 0.5f, 0.5f, 1.0f);
    Color srgb_gray = linear_gray.ToColor(true); // sRGB conversion

    // 0.5 linear -> sRGB formula: 1.055 * pow(0.5, 1/2.4) - 0.055 approx 0.73535
    // 0.73535 * 255 = 187.5 -> 188
    EXPECT_NEAR(srgb_gray.r, 188, 1);

    // Non-sRGB (simple scale)
    Color linear_scaled = linear_gray.ToColor(false);
    EXPECT_EQ(linear_scaled.r, 128); // 0.5 * 255 = 127.5 -> 128 (round)
}

TEST_F(MathColorTest, HSV_Conversion)
{
    // Red: H=0, S=1, V=1
    auto red = LinearColor::Red();
    auto hsv = red.LinearRGBToHSV();
    EXPECT_FLOAT_EQ(hsv.r, 0.0f); // Hue
    EXPECT_FLOAT_EQ(hsv.g, 1.0f); // Sat
    EXPECT_FLOAT_EQ(hsv.b, 1.0f); // Val

    auto back_to_linear = hsv.HSVToLinearRGB();
    EXPECT_TRUE(red.IsNearlyEqual(back_to_linear));
}


// Ray Tests
class MathRayTest : public ::testing::Test{};

template <typename T>
void test_ray_intersection()
{
    using Vec3Type = Vector3Impl<T>;
    using AABBType = AABBImpl<T>;
    using RayType = RayImpl<T>;

    RayType ray(Vec3Type(0, 0, 10), Vec3Type(0, 0, -1)); // Pointing down at origin

    // It normalizes direction?
    // Direction was (0,0,-1) length 1.

    AABBType box(Vec3Type(-1, -1, -1), Vec3Type(1, 1, 1));

    T dist = 0;
    EXPECT_TRUE(ray.Intersects(box, dist));
    // Ray starts at z=10, box top is z=1. dist should be 9.
    EXPECT_NEAR(dist, 9, EPSILON<T>);

    // Ray misses
    RayType ray_miss(Vec3Type(5, 5, 5), Vec3Type(0, 1, 0));
    EXPECT_FALSE(ray_miss.Intersects(box));

    // 3. Ray starts Inside
    // Origin(0,0,0) is inside the box (-1,-1,-1 ~ 1,1,1)
    RayType ray_inside(Vec3Type(0, 0, 0), Vec3Type(1, 0, 0)); // +X 방향으로 발사

    EXPECT_TRUE(ray_inside.Intersects(box, dist));

    // [분석]
    // X축 Slab: (-1 - 0)/1 = -1(진입), (1 - 0)/1 = 1(탈출)
    // t_min = -1, t_max = 1
    //
    // 바뀐 로직: out_distance = (t_min >= 0) ? t_min : t_max;
    // t_min(-1) < 0 이므로 t_max(1)을 선택해야 함.

    // 기대 결과: 음수(-1)가 아니라 양수(1)이어야 함
    EXPECT_GT(dist, static_cast<T>(0)); // 거리는 양수여야 함
    EXPECT_NEAR(dist, static_cast<T>(1), EPSILON<T>); // 원점에서 오른쪽 벽(x=1)까지 거리
}

TEST_F(MathRayTest, float_Intersection) { test_ray_intersection<f32>(); }
TEST_F(MathRayTest, double_Intersection) { test_ray_intersection<f64>(); }

// MathUtility Tests
class MathUtilityTest : public ::testing::Test{};

TEST_F(MathUtilityTest, AbsImpl_vs_StdAbs)
{
    f32 values[] = { 0.0f, -0.0f, 1.0f, -1.0f, 123.456f, -123.456f, std::numeric_limits<f32>::infinity(), -std::numeric_limits<f32>::infinity() };
    for (f32 v : values)
    {
        EXPECT_EQ(math::detail::AbsImpl(v), std::abs(v));
    }
}

TEST_F(MathUtilityTest, Fmod_vs_StdFmod)
{
    struct Case { f32 x; f32 y; };
    Case cases[] = {
        { 5.3f, 2.0f }, { 18.5f, 4.2f }, { -5.3f, 2.0f }, { 5.3f, -2.0f },
        { 0.0f, 1.0f }, { 1.0f, 1.0f }
    };

    for (const auto& c : cases)
    {
        EXPECT_NEAR(math::detail::Fmod(c.x, c.y), std::fmod(c.x, c.y), EPSILON<f32>);
    }
}

TEST_F(MathUtilityTest, Sqrt_vs_StdSqrt)
{
    f32 values[] = { 0.0f, 1.0f, 2.0f, 4.0f, 100.0f, 0.25f };
    for (f32 v : values)
    {
        EXPECT_NEAR(math::detail::Sqrt(v), std::sqrt(v), EPSILON<f32>);
    }

    // NaN check for negative
    EXPECT_TRUE(std::isnan(math::detail::Sqrt(-1.0f)));
}

TEST_F(MathUtilityTest, Exp_vs_StdExp)
{
    f32 values[] = { 0.0f, 1.0f, -1.0f, 0.5f, 2.0f };
    for (f32 v : values)
    {
        // Relaxed tolerance for approximation
        EXPECT_NEAR(math::detail::Exp(v), std::exp(v), 1e-5f);
    }
}

TEST_F(MathUtilityTest, Ln_vs_StdLog)
{
    f32 values[] = { 1.0f, 2.71828f, 10.0f, 0.5f };
    for (f32 v : values)
    {
        EXPECT_NEAR(math::detail::Ln(v), std::log(v), EPSILON<f32>);
    }
}

TEST_F(MathUtilityTest, Pow_vs_StdPow)
{
    struct Case { f32 b; f32 e; };
    Case cases[] = {
        { 2.0f, 3.0f }, { 2.0f, 0.0f }, { 2.0f, 1.0f },
        { 4.0f, 0.5f }, { 2.0f, -1.0f }, { 2.5f, 2.0f }
    };

    for (const auto& c : cases)
    {
        EXPECT_NEAR(math::detail::Pow(c.b, c.e), std::pow(c.b, c.e), EPSILON<f32>);
    }
}

TEST_F(MathUtilityTest, Classification_Functions)
{
    f32 inf = std::numeric_limits<f32>::infinity();
    f32 nan = std::numeric_limits<f32>::quiet_NaN();
    f32 norm = 1.0f;

    EXPECT_EQ(math::detail::IsNaN(nan), std::isnan(nan));
    EXPECT_EQ(math::detail::IsNaN(norm), std::isnan(norm));

    EXPECT_EQ(math::detail::IsInfinite(inf), std::isinf(inf));
    EXPECT_EQ(math::detail::IsInfinite(-inf), std::isinf(-inf));
    EXPECT_EQ(math::detail::IsInfinite(norm), std::isinf(norm));

    EXPECT_EQ(math::detail::IsFinite(norm), std::isfinite(norm));
    EXPECT_EQ(math::detail::IsFinite(inf), std::isfinite(inf));
    EXPECT_EQ(math::detail::IsFinite(nan), std::isfinite(nan));
}

TEST_F(MathUtilityTest, CopySign_vs_StdCopySign)
{
    struct Case { f32 n; f32 s; };
    Case cases[] = {
        { 1.0f, 1.0f }, { 1.0f, -1.0f }, { -1.0f, 1.0f }, { -1.0f, -1.0f }
    };
    for (const auto& c : cases)
    {
        EXPECT_EQ(math::detail::CopySign(c.n, c.s), std::copysign(c.n, c.s));
    }
}

namespace se_math_unit_test::constexpr_checks
{
constexpr f32 SQRT_VAL = Sqrt(4.0f);
static_assert(IsNearlyEqual(SQRT_VAL, 2.0f));

constexpr f32 POW_VAL = Pow(2.0f, 3.0f);
static_assert(IsNearlyEqual(POW_VAL, 8.0f));

constexpr f32 ABS_VAL = Abs(-10.0f);
static_assert(IsNearlyEqual(ABS_VAL, 10.0f));

constexpr f32 FMOD_VAL = Fmod(5.5f, 2.0f);
static_assert(IsNearlyEqual(FMOD_VAL, 1.5f));
} // namespace se_math_unit_test::constexpr_checks
