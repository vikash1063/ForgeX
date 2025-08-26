#include <iostream>
#include "math_utils.h"
#include "divisors.h"

int main()
{
    std::cout << "Add: " << add(10, 5) << "\n";
    std::cout << "Subtract: " << subtract(10, 5) << "\n";
    std::cout << "Divisors of " << 15 << " " << divisors(15) << "\n";
    return 0;
}