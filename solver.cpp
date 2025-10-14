#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <utility> // For std::pair
#include <stdexcept> // For std::runtime_error

// A class to manage the state and logic of the SAT encoding process.
class MetroEncoder {
public:
    // Reads problem parameters and metro line data from the input file.
    void readInput(const std::string& filename) {
        std::ifstream inFile(filename);
        if (!inFile) {
            throw std::runtime_error("Error: Could not open input file " + filename);
        }

        int scenario;
        inFile >> scenario; // Scenario 1 or 2, not used in this encoder's logic but read to follow format.

        inFile >> N >> M >> K >> J;

        start_points.resize(K);
        end_points.resize(K);

        for (int k = 0; k < K; ++k) {
            inFile >> start_points[k].first >> start_points[k].second;
            inFile >> end_points[k].first >> end_points[k].second;
        }

        std::cout << "Read problem: Grid(" << N << "x" << M << "), " << K << " lines, " << J << " max turns." << std::endl;
    }

    // Main function to orchestrate the generation of all CNF clauses.
    void buildConstraints() {
        std::cout << "Building path connectivity constraints..." << std::endl;
        buildPathConnectivityConstraints();
        std::cout << "Building uniqueness constraints..." << std::endl;
        buildUniquenessConstraints();
        std::cout << "Building turn cap constraints..." << std::endl;
        buildTurnCapConstraints();
    }

    // Writes all generated clauses to an output file in DIMACS CNF format.
    void writeOutput(const std::string& filename) {
        std::ofstream outFile(filename);
        if (!outFile) {
            throw std::runtime_error("Error: Could not open output file " + filename);
        }

        // The problem line required by DIMACS format
        outFile << "p cnf " << total_variables << " " << clauses.size() << std::endl;

        // Write each clause, one per line, terminated by a 0.
        for (const auto& clause : clauses) {
            for (int literal : clause) {
                outFile << literal << " ";
            }
            outFile << "0" << std::endl;
        }

        std::cout << "Successfully wrote " << total_variables << " variables and "
                  << clauses.size() << " clauses to " << filename << std::endl;
    }

private:
    // Problem parameters
    int N, M, K, J;
    std::vector<std::pair<int, int>> start_points;
    std::vector<std::pair<int, int>> end_points;

    // Stores all CNF clauses. Each inner vector is a single clause.
    std::vector<std::vector<int>> clauses;
    int total_variables = 0;

    // --- Variable Mapping ---
    // Calculates the unique integer ID for each type of boolean variable.
    // This is done by partitioning the integer space.

    int var_h(int i, int j, int k) const {
        return 1 + (k * (N - 1) * M) + (j * (N - 1)) + i;
    }

    int var_v(int i, int j, int k) const {
        int h_vars = (N - 1) * M * K;
        return h_vars + 1 + (k * N * (M - 1)) + (j * N) + i;
    }
    
    // ** NEW ** Variable indicating if line k occupies cell (i, j)
    int var_occ(int i, int j, int k) const {
        int h_vars = (N - 1) * M * K;
        int v_vars = N * (M - 1) * K;
        return h_vars + v_vars + 1 + (k * N * M) + (j * N) + i;
    }

    int var_t(int i, int j, int k) const {
        int h_vars = (N - 1) * M * K;
        int v_vars = N * (M - 1) * K;
        int occ_vars = N * M * K;
        return h_vars + v_vars + occ_vars + 1 + (k * N * M) + (j * N) + i;
    }

    int var_c(int i, int j, int d, int k) const {
        int h_vars = (N - 1) * M * K;
        int v_vars = N * (M - 1) * K;
        int occ_vars = N * M * K;
        int t_vars = N * M * K;
        return h_vars + v_vars + occ_vars + t_vars + 1 + (k * N * M * (J + 1)) + (j * N * (J + 1)) + (i * (J + 1)) + (d - 1);
    }
    
    void addClause(const std::vector<int>& clause) {
        clauses.push_back(clause);
    }

    // --- Constraint Building Functions ---

    void buildPathConnectivityConstraints() {
        for (int k = 0; k < K; ++k) {
            for (int j = 0; j < M; ++j) {
                for (int i = 0; i < N; ++i) {
                    std::vector<int> neighbors;
                    if (i > 0)     neighbors.push_back(var_h(i - 1, j, k)); // Left
                    if (i < N - 1) neighbors.push_back(var_h(i, j, k));     // Right
                    if (j > 0)     neighbors.push_back(var_v(i, j - 1, k)); // Up
                    if (j < M - 1) neighbors.push_back(var_v(i, j, k));     // Down
                    
                    bool is_start = (start_points[k].first == i && start_points[k].second == j);
                    bool is_end = (end_points[k].first == i && end_points[k].second == j);

                    if (is_start || is_end) {
                        addClause(neighbors);
                        for (size_t n1 = 0; n1 < neighbors.size(); ++n1) {
                            for (size_t n2 = n1 + 1; n2 < neighbors.size(); ++n2) {
                                addClause({-neighbors[n1], -neighbors[n2]});
                            }
                        }
                    } else {
                        for (size_t n1 = 0; n1 < neighbors.size(); ++n1) {
                            std::vector<int> others;
                            for (size_t n2 = 0; n2 < neighbors.size(); ++n2) {
                                if (n1 != n2) others.push_back(neighbors[n2]);
                            }
                            if (others.empty()) continue;

                            std::vector<int> at_least_one = {-neighbors[n1]};
                            at_least_one.insert(at_least_one.end(), others.begin(), others.end());
                            addClause(at_least_one);

                             for (size_t o1 = 0; o1 < others.size(); ++o1) {
                                for (size_t o2 = o1 + 1; o2 < others.size(); ++o2) {
                                    addClause({-neighbors[n1], -others[o1], -others[o2]});
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    void buildUniquenessConstraints() {
        // --- [START] MODIFICATION ---
        // Part A: Define occupation variables.
        // occ_ijk <=> (any adjacent segment of line k is active)
        for (int k = 0; k < K; ++k) {
            for (int j = 0; j < M; ++j) {
                for (int i = 0; i < N; ++i) {
                    int occ_ijk = var_occ(i, j, k);
                    std::vector<int> neighbors;
                    if (i > 0)     neighbors.push_back(var_h(i - 1, j, k));
                    if (i < N - 1) neighbors.push_back(var_h(i, j, k));
                    if (j > 0)     neighbors.push_back(var_v(i, j - 1, k));
                    if (j < M - 1) neighbors.push_back(var_v(i, j, k));

                    // occ_ijk => (neighbor1 V neighbor2 V ...)
                    std::vector<int> implies_neighbors = {-occ_ijk};
                    implies_neighbors.insert(implies_neighbors.end(), neighbors.begin(), neighbors.end());
                    addClause(implies_neighbors);

                    // (neighbor1 V neighbor2 V ...) => occ_ijk
                    for (int neighbor_var : neighbors) {
                        addClause({-neighbor_var, occ_ijk});
                    }
                }
            }
        }

        // Part B: Enforce at most one line per cell.
        for (int j = 0; j < M; ++j) {
            for (int i = 0; i < N; ++i) {
                for (int k1 = 0; k1 < K; ++k1) {
                    for (int k2 = k1 + 1; k2 < K; ++k2) {
                        addClause({-var_occ(i, j, k1), -var_occ(i, j, k2)});
                    }
                }
            }
        }
        // --- [END] MODIFICATION ---

        // (The original segment-uniqueness constraints are still useful and can be kept)
        for (int j = 0; j < M; ++j) {
            for (int i = 0; i < N - 1; ++i) {
                for (int k1 = 0; k1 < K; ++k1) {
                    for (int k2 = k1 + 1; k2 < K; ++k2) {
                        addClause({-var_h(i, j, k1), -var_h(i, j, k2)});
                    }
                }
            }
        }
        for (int j = 0; j < M - 1; ++j) {
            for (int i = 0; i < N; ++i) {
                for (int k1 = 0; k1 < K; ++k1) {
                    for (int k2 = k1 + 1; k2 < K; ++k2) {
                        addClause({-var_v(i, j, k1), -var_v(i, j, k2)});
                    }
                }
            }
        }
    }

    void buildTurnCapConstraints() {
        for (int k = 0; k < K; ++k) {
            for (int j = 0; j < M; ++j) {
                for (int i = 0; i < N; ++i) {
                    int t_ijk = var_t(i, j, k);
                    int h_left  = (i > 0) ? var_h(i - 1, j, k) : 0;
                    int h_right = (i < N - 1) ? var_h(i, j, k) : 0;
                    int v_up    = (j > 0) ? var_v(i, j - 1, k) : 0;
                    int v_down  = (j < M - 1) ? var_v(i, j, k) : 0;

                    std::vector<int> horz, vert;
                    if (h_left) horz.push_back(h_left);
                    if (h_right) horz.push_back(h_right);
                    if (v_up) vert.push_back(v_up);
                    if (v_down) vert.push_back(v_down);

                    if (horz.empty() || vert.empty()) {
                        addClause({-t_ijk});
                        continue;
                    }
                    
                    std::vector<int> clause1 = {-t_ijk};
                    clause1.insert(clause1.end(), horz.begin(), horz.end());
                    addClause(clause1);
                    
                    std::vector<int> clause2 = {-t_ijk};
                    clause2.insert(clause2.end(), vert.begin(), vert.end());
                    addClause(clause2);

                    for(int h : horz) {
                        for (int v : vert) {
                            addClause({-h, -v, t_ijk});
                        }
                    }
                }
            }
            
            for (int j = 0; j < M; ++j) {
                for (int i = 0; i < N; ++i) {
                    for (int d = 1; d <= J + 1; ++d) {
                        int current_c = var_c(i, j, d, k);
                        int turn_here = var_t(i, j, k);

                        if (i == 0 && j == 0) {
                            if (d == 1) {
                                addClause({-current_c, turn_here});
                                addClause({current_c, -turn_here});
                            } else {
                                addClause({-current_c});
                            }
                        } else {
                            int prev_i = (i > 0) ? i - 1 : N - 1;
                            int prev_j = (i > 0) ? j : j - 1;
                            
                            int prev_c_d = var_c(prev_i, prev_j, d, k);
                            int prev_c_d_minus_1 = (d > 1) ? var_c(prev_i, prev_j, d - 1, k) : 0;

                            if (prev_c_d_minus_1 != 0) {
                                addClause({-current_c, prev_c_d, prev_c_d_minus_1});
                            }
                            addClause({-current_c, prev_c_d, turn_here});
                            
                            addClause({-prev_c_d, current_c});
                            if (prev_c_d_minus_1 != 0) {
                                addClause({-prev_c_d_minus_1, -turn_here, current_c});
                            } else {
                                addClause({-turn_here, current_c});
                            }
                        }
                    }
                }
            }

            addClause({-var_c(N - 1, M - 1, J + 1, k)});
        }
        
        int h_vars = (N - 1) * M * K;
        int v_vars = N * (M - 1) * K;
        int occ_vars = N * M * K;
        int t_vars = N * M * K;
        int c_vars = N * M * (J + 1) * K;
        total_variables = h_vars + v_vars + occ_vars + t_vars + c_vars;
    }
};

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <input_file.city> <output_file.satinput>" << std::endl;
        return 1;
    }

    std::string input_filename = argv[1];
    std::string output_filename = argv[2];

    try {
        MetroEncoder encoder;
        encoder.readInput(input_filename);
        encoder.buildConstraints();
        encoder.writeOutput(output_filename);

    } catch (const std::exception& e) {
        std::cerr << "An error occurred: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
