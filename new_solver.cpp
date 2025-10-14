#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <utility>
#include <stdexcept>
#include <set>
#include <queue>
#include <algorithm>

// --- Data Structures ---

// Represents a point on the grid.
struct Point {
    int x, y;
    // Needed to use Point in a std::set
    bool operator<(const Point& other) const {
        if (y != other.y) return y < other.y;
        return x < other.x;
    }
    bool operator==(const Point& other) const {
        return x == other.x && y == other.y;
    }
};

// Represents one possible path for a metro line.
struct Path {
    std::string moves;       // The sequence of moves, e.g., "UURR"
    std::set<Point> cells;   // The set of grid cells this path occupies
};

// Represents all possible valid paths for a single metro line.
using MetroLine = std::vector<Path>;

// State for the BFS path generation.
struct BFSState {
    Point pos;
    std::string moves;
    int turns;
    char last_dir; // 'H' for horizontal, 'V' for vertical, ' ' for start
};

// A class to manage the state and logic of the SAT encoding process.
class MetroEncoder {
public:
    void readInput(const std::string& filename) {
        std::ifstream inFile(filename);
        if (!inFile) throw std::runtime_error("Error: Could not open input file " + filename);
        
        int scenario;
        inFile >> scenario >> N >> M >> K >> J;
        start_points.resize(K);
        end_points.resize(K);

        for (int k = 0; k < K; ++k) {
            inFile >> start_points[k].x >> start_points[k].y;
            inFile >> end_points[k].x >> end_points[k].y;
        }

        std::cout << "Read problem: Grid(" << N << "x" << M << "), " << K << " lines, " << J << " max turns." << std::endl;
    }

    // Main dispatcher: chooses the encoding strategy based on J.
    void solve(const std::string& output_filename) {
        if (J <= 2) {
            std::cout << "Using high-level path-based encoder for J=" << J << std::endl;
            solveWithHighLevelEncoder(output_filename);
        } else {
            std::cout << "Using general segment-based encoder for J=" << J << std::endl;
            solveWithGeneralEncoder(output_filename);
        }
    }

private:
    // --- General Parameters ---
    int N, M, K, J;
    std::vector<Point> start_points;
    std::vector<Point> end_points;
    std::vector<std::vector<int>> clauses;
    int total_variables = 0;

    // --- High-Level Encoder (J <= 2) ---

    void solveWithHighLevelEncoder(const std::string& output_filename) {
        std::vector<MetroLine> allMetroLines(K);
        std::cout << "Pre-computing all possible paths..." << std::endl;
        for (int k = 0; k < K; ++k) {
            allMetroLines[k] = generatePathsForLine(k, J);
            if (allMetroLines[k].empty()) {
                std::cout << "Line " << k << " has no possible paths. Problem is UNSAT." << std::endl;
                writeUnsat(output_filename);
                return;
            }
        }
        std::cout << "Path pre-computation complete." << std::endl;

        // Special case: J=0 is deterministic, no SAT solver needed.
        if (J == 0) {
            solveJ0Deterministically(allMetroLines, output_filename);
            return;
        }

        // --- SAT encoding for J=1, J=2 ---
        int var_counter = 1;
        std::vector<std::vector<int>> path_vars(K);
        for (int k = 0; k < K; ++k) {
            for (size_t i = 0; i < allMetroLines[k].size(); ++i) {
                path_vars[k].push_back(var_counter++);
            }
        }
        total_variables = var_counter - 1;

        // Constraint 1: Each metro must choose exactly one path.
        for (int k = 0; k < K; ++k) {
            addClause(path_vars[k]); // At least one path
            for (size_t i = 0; i < path_vars[k].size(); ++i) {
                for (size_t j = i + 1; j < path_vars[k].size(); ++j) {
                    addClause({-path_vars[k][i], -path_vars[k][j]}); // At most one path
                }
            }
        }
        
        // Constraint 2: No two chosen paths may intersect.
        for (int k1 = 0; k1 < K; ++k1) {
            for (int k2 = k1 + 1; k2 < K; ++k2) {
                for (size_t i = 0; i < allMetroLines[k1].size(); ++i) {
                    for (size_t j = 0; j < allMetroLines[k2].size(); ++j) {
                        if (pathsIntersect(allMetroLines[k1][i], allMetroLines[k2][j])) {
                            addClause({-path_vars[k1][i], -path_vars[k2][j]});
                        }
                    }
                }
            }
        }
        
        writeOutput(output_filename);
    }

    MetroLine generatePathsForLine(int k, int max_turns) {
        MetroLine valid_paths;
        std::queue<BFSState> q;
        std::set<Point> start_set; 
        start_set.insert(start_points[k]);

        q.push({start_points[k], "", 0, ' '});
        
        while (!q.empty()) {
            BFSState current = q.front();
            q.pop();

            if (current.pos == end_points[k]) {
                Path p;
                p.moves = current.moves;
                // Reconstruct cell set from moves
                Point temp = start_points[k];
                p.cells.insert(temp);
                for (char move : p.moves) {
                    if (move == 'R') temp.x++;
                    else if (move == 'L') temp.x--;
                    else if (move == 'D') temp.y++;
                    else if (move == 'U') temp.y--;
                    p.cells.insert(temp);
                }
                valid_paths.push_back(p);
                continue;
            }

            // Directions: R, L, D, U
            int dx[] = {1, -1, 0, 0};
            int dy[] = {0, 0, 1, -1};
            char move_char[] = {'R', 'L', 'D', 'U'};
            char move_dir[] = {'H', 'H', 'V', 'V'};

            for (int i = 0; i < 4; ++i) {
                Point next_pos = {current.pos.x + dx[i], current.pos.y + dy[i]};
                
                if (next_pos.x < 0 || next_pos.x >= N || next_pos.y < 0 || next_pos.y >= M) continue;

                int new_turns = current.turns;
                if (current.last_dir != ' ' && current.last_dir != move_dir[i]) {
                    new_turns++;
                }

                if (new_turns <= max_turns) {
                    // Simple cycle check: don't step back immediately
                    if (current.moves.length() > 0) {
                        char last_move = current.moves.back();
                        if ((last_move == 'L' && move_char[i] == 'R') || (last_move == 'R' && move_char[i] == 'L') ||
                            (last_move == 'U' && move_char[i] == 'D') || (last_move == 'D' && move_char[i] == 'U')) {
                            continue;
                        }
                    }
                    q.push({next_pos, current.moves + move_char[i], new_turns, move_dir[i]});
                }
            }
        }
        return valid_paths;
    }
    
    bool pathsIntersect(const Path& p1, const Path& p2) const {
        for (const auto& cell1 : p1.cells) {
            if (p2.cells.count(cell1)) {
                return true;
            }
        }
        return false;
    }

    void solveJ0Deterministically(const std::vector<MetroLine>& allMetroLines, const std::string& output_filename) {
        for (int k1 = 0; k1 < K; ++k1) {
            for (int k2 = k1 + 1; k2 < K; ++k2) {
                if (pathsIntersect(allMetroLines[k1][0], allMetroLines[k2][0])) {
                    std::cout << "Deterministic check failed: Lines " << k1 << " and " << k2 << " intersect." << std::endl;
                    writeUnsat(output_filename); // Replace with direct .metromap writing if needed
                    return;
                }
            }
        }
        
        std::cout << "Deterministic check passed. Writing solution." << std::endl;
        // Since it's SAT, we can write the metromap directly.
        std::ofstream outFile(output_filename.substr(0, output_filename.find_last_of('.')) + ".metromap");
         for (int k = 0; k < K; ++k) {
            outFile << allMetroLines[k][0].moves << "0" << std::endl;
        }
    }


    // --- General Segment-Based Encoder (J > 2) ---

    void solveWithGeneralEncoder(const std::string& output_filename) {
        buildPathConnectivityConstraints();
        buildUniquenessConstraints();
        buildTurnCapConstraints();
        writeOutput(output_filename);
    }
    
    // --- Helper Functions ---
    void addClause(const std::vector<int>& clause) { clauses.push_back(clause); }

    void writeOutput(const std::string& filename) {
        std::ofstream outFile(filename);
        if (!outFile) throw std::runtime_error("Error: Could not open output file " + filename);
        outFile << "p cnf " << total_variables << " " << clauses.size() << std::endl;
        for (const auto& clause : clauses) {
            for (int literal : clause) {
                outFile << literal << " ";
            }
            outFile << "0" << std::endl;
        }
        std::cout << "Successfully wrote " << total_variables << " variables and " << clauses.size() << " clauses to " << filename << std::endl;
    }

     void writeUnsat(const std::string& filename) {
        std::ofstream outFile(filename);
        if (!outFile) throw std::runtime_error("Error: Could not open output file " + filename);
        outFile << "p cnf 1 1" << std::endl << "1 0" << std::endl << "-1 0" << std::endl;
        std::cout << "Wrote trivial UNSAT formula to " << filename << std::endl;
    }

    // --- Variable Mapping (for General Encoder) ---
    int var_h(int i, int j, int k) const { return 1 + (k * (N - 1) * M) + (j * (N - 1)) + i; }
    int var_v(int i, int j, int k) const { int h_vars = (N - 1) * M * K; return h_vars + 1 + (k * N * (M - 1)) + (j * N) + i; }
    int var_occ(int i, int j, int k) const { int h_vars = (N - 1) * M * K; int v_vars = N * (M - 1) * K; return h_vars + v_vars + 1 + (k * N * M) + (j * N) + i; }
    int var_t(int i, int j, int k) const { int h_vars = (N - 1) * M * K; int v_vars = N * (M - 1) * K; int occ_vars = N * M * K; return h_vars + v_vars + occ_vars + 1 + (k * N * M) + (j * N) + i; }
    int var_c(int i, int j, int d, int k) const { int h_vars = (N - 1) * M * K; int v_vars = N * (M - 1) * K; int occ_vars = N * M * K; int t_vars = N * M * K; return h_vars + v_vars + occ_vars + t_vars + 1 + (k * N * M * (J + 1)) + (j * N * (J + 1)) + (i * (J + 1)) + (d - 1); }

    // --- Constraint Building (for General Encoder) ---
    void buildPathConnectivityConstraints();
    void buildUniquenessConstraints();
    void buildTurnCapConstraints();
};

// Implementation of general encoder methods must be outside the class if defined after use.
void MetroEncoder::buildPathConnectivityConstraints() {
    for (int k = 0; k < K; ++k) {
        for (int j = 0; j < M; ++j) {
            for (int i = 0; i < N; ++i) {
                std::vector<int> neighbors;
                if (i > 0)     neighbors.push_back(var_h(i - 1, j, k));
                if (i < N - 1) neighbors.push_back(var_h(i, j, k));
                if (j > 0)     neighbors.push_back(var_v(i, j - 1, k));
                if (j < M - 1) neighbors.push_back(var_v(i, j, k));
                
                bool is_start = (start_points[k].x == i && start_points[k].y == j);
                bool is_end = (end_points[k].x == i && end_points[k].y == j);

                if (is_start || is_end) {
                    if(!neighbors.empty()) addClause(neighbors);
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

void MetroEncoder::buildUniquenessConstraints() {
    for (int k = 0; k < K; ++k) {
        for (int j = 0; j < M; ++j) {
            for (int i = 0; i < N; ++i) {
                int occ_ijk = var_occ(i, j, k);
                std::vector<int> neighbors;
                if (i > 0)     neighbors.push_back(var_h(i - 1, j, k));
                if (i < N - 1) neighbors.push_back(var_h(i, j, k));
                if (j > 0)     neighbors.push_back(var_v(i, j - 1, k));
                if (j < M - 1) neighbors.push_back(var_v(i, j, k));

                if (!neighbors.empty()) {
                    std::vector<int> implies_neighbors = {-occ_ijk};
                    implies_neighbors.insert(implies_neighbors.end(), neighbors.begin(), neighbors.end());
                    addClause(implies_neighbors);
                } else {
                     addClause({-occ_ijk});
                }
                
                for (int neighbor_var : neighbors) {
                    addClause({-neighbor_var, occ_ijk});
                }
            }
        }
    }

    for (int j = 0; j < M; ++j) {
        for (int i = 0; i < N; ++i) {
            for (int k1 = 0; k1 < K; ++k1) {
                for (int k2 = k1 + 1; k2 < K; ++k2) {
                    addClause({-var_occ(i, j, k1), -var_occ(i, j, k2)});
                }
            }
        }
    }
}

void MetroEncoder::buildTurnCapConstraints() {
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

                        if (prev_c_d_minus_1 != 0) addClause({-current_c, prev_c_d, prev_c_d_minus_1});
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
        encoder.solve(output_filename);
    } catch (const std::exception& e) {
        std::cerr << "An error occurred: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}

