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

    // Variable for a horizontal segment for line k starting at (i, j)
    int var_h(int i, int j, int k) const {
        // Base offset + line's block + row's block + column
        return 1 + (k * (N - 1) * M) + (j * (N - 1)) + i;
    }

    // Variable for a vertical segment for line k starting at (i, j)
    int var_v(int i, int j, int k) const {
        int h_vars = (N - 1) * M * K;
        return h_vars + 1 + (k * N * (M - 1)) + (j * N) + i;
    }

    // Variable indicating a turn for line k at cell (i, j)
    int var_t(int i, int j, int k) const {
        int h_vars = (N - 1) * M * K;
        int v_vars = N * (M - 1) * K;
        return h_vars + v_vars + 1 + (k * N * M) + (j * N) + i;
    }

    // Variable for the sequential turn counter. True if turn count is >= d.
    int var_c(int i, int j, int d, int k) const {
        int h_vars = (N - 1) * M * K;
        int v_vars = N * (M - 1) * K;
        int t_vars = N * M * K;
        // d is 1-indexed (1 to J+1)
        return h_vars + v_vars + t_vars + 1 + (k * N * M * (J + 1)) + (j * N * (J + 1)) + (i * (J + 1)) + (d - 1);
    }
    
    // Helper to add a clause to the main list
    void addClause(const std::vector<int>& clause) {
        clauses.push_back(clause);
    }

    // --- Constraint Building Functions ---

    // 3.1: Path Connectivity and Start/End Conditions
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
                        // Degree must be exactly 1 for start/end points.
                        // At least one neighbor must be true.
                        addClause(neighbors);
                        // At most one neighbor can be true (pairwise negation).
                        for (size_t n1 = 0; n1 < neighbors.size(); ++n1) {
                            for (size_t n2 = n1 + 1; n2 < neighbors.size(); ++n2) {
                                addClause({-neighbors[n1], -neighbors[n2]});
                            }
                        }
                    } else {
                        // Degree must be 0 or 2 for intermediate points.
                        // If one neighbor is active, exactly one other must be active.
                        // Encodes: n1 => (n2 XOR n3 XOR ...), etc.
                        for (size_t n1 = 0; n1 < neighbors.size(); ++n1) {
                            std::vector<int> others;
                            for (size_t n2 = 0; n2 < neighbors.size(); ++n2) {
                                if (n1 != n2) others.push_back(neighbors[n2]);
                            }
                            if (others.empty()) continue;

                            // Implication: -n1 V (exactly one of others)
                            // -n1 V (o1 V o2 V o3)
                            std::vector<int> at_least_one = {-neighbors[n1]};
                            at_least_one.insert(at_least_one.end(), others.begin(), others.end());
                            addClause(at_least_one);

                            // -n1 V (-o1 V -o2), etc. for at most one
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

    // 3.2: Uniqueness Conditions
    void buildUniquenessConstraints() {
        // At most one line can use any horizontal segment.
        for (int j = 0; j < M; ++j) {
            for (int i = 0; i < N - 1; ++i) {
                for (int k1 = 0; k1 < K; ++k1) {
                    for (int k2 = k1 + 1; k2 < K; ++k2) {
                        addClause({-var_h(i, j, k1), -var_h(i, j, k2)});
                    }
                }
            }
        }
        // At most one line can use any vertical segment.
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

    // 3.3: Cap on Turns using Sequential Counter
    void buildTurnCapConstraints() {
        for (int k = 0; k < K; ++k) {
            // Part A: Define what a turn is.
            // T_ijk <=> (H_left V H_right) & (V_up V V_down)
            for (int j = 0; j < M; ++j) {
                for (int i = 0; i < N; ++i) {
                    int t_ijk = var_t(i, j, k);
                    int h_left  = (i > 0) ? var_h(i - 1, j, k) : 0;
                    int h_right = (i < N - 1) ? var_h(i, j, k) : 0;
                    int v_up    = (j > 0) ? var_v(i, j - 1, k) : 0;
                    int v_down  = (j < M - 1) ? var_v(i, j, k) : 0;

                    // Filter out non-existent neighbors
                    std::vector<int> horz, vert;
                    if (h_left) horz.push_back(h_left);
                    if (h_right) horz.push_back(h_right);
                    if (v_up) vert.push_back(v_up);
                    if (v_down) vert.push_back(v_down);

                    if (horz.empty() || vert.empty()) {
                        addClause({-t_ijk}); // Cannot turn if no horizontal/vertical options
                        continue;
                    }
                    
                    // T_ijk => (H_left V H_right)
                    std::vector<int> clause1 = {-t_ijk};
                    clause1.insert(clause1.end(), horz.begin(), horz.end());
                    addClause(clause1);
                    
                    // T_ijk => (V_up V V_down)
                    std::vector<int> clause2 = {-t_ijk};
                    clause2.insert(clause2.end(), vert.begin(), vert.end());
                    addClause(clause2);

                    // (H_left V H_right) & (V_up V V_down) => T_ijk
                    for(int h : horz) {
                        for (int v : vert) {
                            addClause({-h, -v, t_ijk});
                        }
                    }
                }
            }
            
            // Part B: Build the sequential counter for turns.
            for (int j = 0; j < M; ++j) {
                for (int i = 0; i < N; ++i) {
                    for (int d = 1; d <= J + 1; ++d) {
                        int current_c = var_c(i, j, d, k);
                        int turn_here = var_t(i, j, k);

                        if (i == 0 && j == 0) { // Base case for the counter
                            if (d == 1) { // C_0,0,1 <=> T_0,0,k
                                addClause({-current_c, turn_here});
                                addClause({current_c, -turn_here});
                            } else { // C_0,0,d must be false for d > 1
                                addClause({-current_c});
                            }
                        } else { // Recursive step
                            // Get previous cell in row-major order
                            int prev_i = (i > 0) ? i - 1 : N - 1;
                            int prev_j = (i > 0) ? j : j - 1;
                            
                            int prev_c_d = var_c(prev_i, prev_j, d, k);
                            int prev_c_d_minus_1 = (d > 1) ? var_c(prev_i, prev_j, d - 1, k) : 0;

                            // Logic: C_curr,d <=> C_prev,d V (C_prev,d-1 & T_curr)
                            // A <=> B V (C & D)
                            // A => B V (C & D)  --->  -A V B V C  AND  -A V B V D
                            addClause({-current_c, prev_c_d, prev_c_d_minus_1});
                            addClause({-current_c, prev_c_d, turn_here});
                            // B V (C & D) => A  --->  -B V A  AND  -C V -D V A
                            addClause({-prev_c_d, current_c});
                            if (prev_c_d_minus_1 != 0) {
                                addClause({-prev_c_d_minus_1, -turn_here, current_c});
                            } else { // Case d=1, C_prev,0 is false
                                addClause({-turn_here, current_c});
                            }
                        }
                    }
                }
            }

            // Part C: Final constraint - total turns must be <= J.
            // This means the counter can never reach J + 1.
            addClause({-var_c(N - 1, M - 1, J + 1, k)});
        }
        
        // After all constraints, calculate total variables used.
        int h_vars = (N - 1) * M * K;
        int v_vars = N * (M - 1) * K;
        int t_vars = N * M * K;
        int c_vars = N * M * (J + 1) * K;
        total_variables = h_vars + v_vars + t_vars + c_vars;
    }
};

// The main function that drives the program.
int main(int argc, char* argv[]) {
    // Basic command-line argument checking.
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <input_file.city> <output_file.satinput>" << std::endl;
        return 1;
    }

    std::string input_filename = argv[1];
    std::string output_filename = argv[2];

    try {
        MetroEncoder encoder;
        
        // 1. Reading the input
        encoder.readInput(input_filename);
        
        // 3. Building all constraints
        encoder.buildConstraints();
        
        // 4. Writing the output
        encoder.writeOutput(output_filename);

    } catch (const std::exception& e) {
        std::cerr << "An error occurred: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
