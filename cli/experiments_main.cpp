/* ReliefRoute batch experiments
   reliefroute-experiments experiments/results/grid.csv [seeds]
 Run from the repository root. See BatchRunner.h for the grid and outputs */
#include <iostream>

#include "BatchRunner.h"

int main(int argc, char* argv[]) {
    return BatchRunner::run(argc, argv, std::cout, std::cerr);
}
