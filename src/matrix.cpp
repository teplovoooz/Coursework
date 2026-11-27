#include "../include/matrix.h"
#include <cmath>
#include <iomanip>
#include <limits>

// ===== Утилиты =====

long long gcd(long long a, long long b)
{
    a = std::abs(a);
    b = std::abs(b);
    while (b)
    {
        long long temp = b;
        b = a % b;
        a = temp;
    }
    return a;
}

long long extendedGcd(long long a, long long b, long long& x, long long& y)
{
    if (b == 0)
    {
        x = 1;
        y = 0;
        return a;
    }
    long long x1, y1;
    long long g = extendedGcd(b, a % b, x1, y1);
    x = y1;
    y = x1 - (a / b) * y1;
    return g;
}

long long modInverse(long long a, long long mod)
{
    long long x, y;
    long long g = extendedGcd(a, mod, x, y);
    if (g != 1)
    {
        throw std::runtime_error("Модульный обратный элемент не существует");
    }
    x %= mod;
    return x < 0 ? x + mod : x;
}

// ===== Класс Matrix =====

using elem_t = Matrix::elem_t;

namespace
{
elem_t multiplyMod(elem_t a, elem_t b, elem_t mod)
{
    if (b == 0 || a <= std::numeric_limits<elem_t>::max() / b)
    {
        return (a * b) % mod;
    }
    elem_t result = 0;
    while (b > 0)
    {
        if (b % 2 != 0)
        {
            result = result >= mod - a ? result - (mod - a) : result + a;
        }
        a = a >= mod - a ? a - (mod - a) : a + a;
        b /= 2;
    }
    return result;
}
}

Matrix::Matrix(size_t rows, size_t cols, elem_t modulus)
    : rows_(rows), cols_(cols), modulus_(modulus), data_(rows * cols, 0)
{
    if (modulus <= 0)
    {
        throw std::invalid_argument("Модуль должен быть положительным");
    }
}

Matrix::Matrix(size_t rows, size_t cols, elem_t modulus, const std::vector<elem_t>& values)
    : rows_(rows), cols_(cols), modulus_(modulus)
{
    if (modulus <= 0)
    {
        throw std::invalid_argument("Модуль должен быть положительным");
    }
    if (values.size() != rows * cols)
    {
        throw std::invalid_argument("Количество элементов не совпадает с размерами матрицы");
    }
    data_.resize(rows * cols);
    for (size_t i = 0; i < data_.size(); ++i)
    {
        data_[i] = normalize(values[i]);
    }
}

Matrix Matrix::identity(size_t size, elem_t modulus)
{
    Matrix mat(size, size, modulus);
    for (size_t i = 0; i < size; ++i)
    {
        mat(i, i) = 1 % modulus;
    }
    return mat;
}

Matrix Matrix::random(size_t rows, size_t cols, elem_t modulus, std::mt19937_64& rng)
{
    Matrix mat(rows, cols, modulus);
    std::uniform_int_distribution<elem_t> dist(0, modulus - 1);
    for (size_t i = 0; i < rows * cols; ++i)
    {
        mat.data_[i] = dist(rng);
    }
    return mat;
}

Matrix Matrix::randomInvertible(size_t size, elem_t modulus, std::mt19937_64& rng, int max_attempts)
{
    for (int attempt = 0; attempt < max_attempts; ++attempt)
    {
        Matrix mat = random(size, size, modulus, rng);
        if (mat.isInvertible())
        {
            return mat;
        }
    }
    throw std::runtime_error("Не удалось сгенерировать обратимую матрицу за отведённое число попыток");
}

elem_t Matrix::normalize(elem_t x) const
{
    x = x % modulus_;
    if (x < 0) x += modulus_;
    return x;
}

elem_t& Matrix::at(size_t i, size_t j)
{
    if (i >= rows_ || j >= cols_)
    {
        throw std::out_of_range("Индекс за границами матрицы");
    }
    return data_[i * cols_ + j];
}

elem_t Matrix::at(size_t i, size_t j) const
{
    if (i >= rows_ || j >= cols_)
    {
        throw std::out_of_range("Индекс за границами матрицы");
    }
    return data_[i * cols_ + j];
}

elem_t& Matrix::operator()(size_t i, size_t j)
{
    return at(i, j);
}

elem_t Matrix::operator()(size_t i, size_t j) const
{
    return at(i, j);
}

Matrix Matrix::operator+(const Matrix& other) const
{
    if (rows_ != other.rows_ || cols_ != other.cols_ || modulus_ != other.modulus_)
    {
        throw std::invalid_argument("Размеры матриц или модули не совпадают");
    }
    Matrix result = *this;
    for (size_t i = 0; i < data_.size(); ++i)
    {
        result.data_[i] = normalize(result.data_[i] + other.data_[i]);
    }
    return result;
}

Matrix Matrix::operator-(const Matrix& other) const
{
    if (rows_ != other.rows_ || cols_ != other.cols_ || modulus_ != other.modulus_)
    {
        throw std::invalid_argument("Размеры матриц или модули не совпадают");
    }
    Matrix result = *this;
    for (size_t i = 0; i < data_.size(); ++i)
    {
        result.data_[i] = normalize(result.data_[i] - other.data_[i]);
    }
    return result;
}

Matrix Matrix::operator*(const Matrix& other) const
{
    if (cols_ != other.rows_ || modulus_ != other.modulus_)
    {
        throw std::invalid_argument("Размеры матриц не согласованы для умножения");
    }

    Matrix result(rows_, other.cols_, modulus_);

    // Использование uint64_t для предотвращения переполнения
    for (size_t i = 0; i < rows_; ++i)
    {
        for (size_t j = 0; j < other.cols_; ++j)
        {
            elem_t sum = 0;
            for (size_t k = 0; k < cols_; ++k)
            {
                elem_t prod = multiplyMod(normalize(at(i, k)),
                                          normalize(other.at(k, j)), modulus_);
                sum = sum >= modulus_ - prod ? sum - (modulus_ - prod) : sum + prod;
            }
            result(i, j) = normalize(sum);
        }
    }

    return result;
}

Matrix Matrix::transpose() const
{
    Matrix result(cols_, rows_, modulus_);
    for (size_t i = 0; i < rows_; ++i)
    {
        for (size_t j = 0; j < cols_; ++j)
        {
            result(j, i) = at(i, j);
        }
    }
    return result;
}

elem_t Matrix::determinant() const
{
    if (rows_ != cols_)
    {
        throw std::invalid_argument("Определитель определён только для квадратных матриц");
    }

    Matrix mat = *this;
    for (auto& value : mat.data_)
    {
        value = normalize(value);
    }

    elem_t det = 1 % modulus_;
    for (size_t col = 0; col < rows_; ++col)
    {
        for (size_t row = col + 1; row < rows_; ++row)
        {
            // Алгоритм Евклида обнуляет столбец без деления по модулю.
            while (mat(row, col) != 0)
            {
                elem_t quotient = mat(col, col) / mat(row, col);
                for (size_t j = col; j < cols_; ++j)
                {
                    elem_t remainder = normalize(
                        mat(col, j) - multiplyMod(quotient, mat(row, j), modulus_));
                    mat(col, j) = mat(row, j);
                    mat(row, j) = remainder;
                }
                det = normalize(-det);
            }
        }
        det = multiplyMod(det, mat(col, col), modulus_);
        if (det == 0) return 0;
    }
    return det;
}

bool Matrix::isInvertible() const
{
    if (rows_ != cols_)
    {
        return false;
    }
    elem_t det = determinant();
    return gcd(det, modulus_) == 1;
}

Matrix Matrix::inverse() const
{
    if (rows_ != cols_)
    {
        throw std::invalid_argument("Только квадратные матрицы могут быть обратимы");
    }

    elem_t det = determinant();
    if (gcd(det, modulus_) != 1)
    {
        throw std::runtime_error("Матрица не обратима: НОД(det, n) ≠ 1");
    }

    size_t n = rows_;
    elem_t det_inv = modInverse(det, modulus_);

    // Вычисляем присоединённую матрицу через миноры
    Matrix adj(n, n, modulus_);
    for (size_t i = 0; i < n; ++i)
    {
        for (size_t j = 0; j < n; ++j)
        {
            // Создаём минор без i-й строки и j-го столбца
            Matrix minor(n - 1, n - 1, modulus_);
            for (size_t mi = 0, ii = 0; mi < n; ++mi)
            {
                if (mi == i) continue;
                for (size_t mj = 0, jj = 0; mj < n; ++mj)
                {
                    if (mj == j) continue;
                    minor(ii, jj) = at(mi, mj);
                    ++jj;
                }
                ++ii;
            }
            elem_t minor_det = minor.determinant();
            if ((i + j) % 2 == 1) minor_det = normalize(-minor_det);
            adj(j, i) = minor_det; // Транспонирование!
        }
    }

    // A⁻¹ = det⁻¹ · adj(A) mod n
    Matrix result(n, n, modulus_);
    for (size_t i = 0; i < n; ++i)
    {
        for (size_t j = 0; j < n; ++j)
        {
            result(i, j) = multiplyMod(det_inv, adj(i, j), modulus_);
        }
    }

    return result;
}

bool Matrix::operator==(const Matrix& other) const
{
    if (rows_ != other.rows_ || cols_ != other.cols_ || modulus_ != other.modulus_)
    {
        return false;
    }
    return data_ == other.data_;
}

std::ostream& operator<<(std::ostream& os, const Matrix& mat)
{
    for (size_t i = 0; i < mat.rows_; ++i)
    {
        os << "[ ";
        for (size_t j = 0; j < mat.cols_; ++j)
        {
            os << std::setw(3) << mat.at(i, j) << " ";
        }
        os << "]\n";
    }
    return os;
}
