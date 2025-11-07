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
#include <map>

// Grid coordinate
struct Point {
    int x, y;
    bool operator<(const Point& other) const {
        return (y == other.y) ? x < other.x : y < other.y;
    }
    bool operator==(const Point& other) const {
        return x == other.x && y == other.y;
    }
};

// Represents a single path for a metro line
struct Path {
    std::string moves;
    std::set<Point> cells;
};

// Represents all possible paths for a single metro line
using MetroLine = std::vector<Path>;

// State for the optimized path generation BFS (only for J>3)
struct PathState {
    Point pos;
    std::string moves;
    int turns;
    char last_dir;
    std::set<Point> visited; // Key addition for cycle prevention
};

class MetroEncoder {
public:
    void readInput(const std::string& filename) {
        std::ifstream inFile(filename);
        if (!inFile) throw std::runtime_error("Could not open " + filename);
        
        inFile >> scenario;
        if (scenario == 1) {
            inFile >> N >> M >> K >> J;
        } else if (scenario == 2) {
            inFile >> N >> M >> K >> J >> P;
        } else {
            throw std::runtime_error("Unknown scenario");
        }
        
        start_points.resize(K); 
        end_points.resize(K);
        for (int k = 0; k < K; ++k) {
            inFile >> start_points[k].x >> start_points[k].y
                   >> end_points[k].x >> end_points[k].y;
        }
        
        if (scenario == 2) {
            popular_cells.resize(P);
            for (int i = 0; i < P; ++i)
                inFile >> popular_cells[i].x >> popular_cells[i].y;
        }

        std::cout << "Read scenario " << scenario << " N=" << N << " M=" << M
                  << " K=" << K << " J=" << J;
        if (scenario == 2) std::cout << " P=" << P;
        std::cout << std::endl;
    }

    void solve(const std::string& output_filename) {
        bool use_high_level = false;

        if (J <= 1) {
            use_high_level = true;
        } else if (J == 2) {
            // Switch to segment-based encoder if the problem is too large
            long long n_plus_m = N + M;
            long long estimated_complexity = (long long)K * n_plus_m * n_plus_m;
            long long memory_threshold = 2000000; // Threshold based on empirical data
            
            std::cout << "J=2 detected. Estimated complexity K*(N+M)^2 = " << estimated_complexity << std::endl;
            std::cout << "Memory threshold is " << memory_threshold << std::endl;
            
            if (estimated_complexity <= memory_threshold) {
                use_high_level = true;
            } else {
                std::cout << "Complexity exceeds threshold. Switching to segment-based encoder." << std::endl;
            }
        }
        
        if (use_high_level) {
            std::cout << "Using high-level path-based encoder for J=" << J << std::endl;
            solveWithHighLevelEncoder(output_filename);
        } else {
            std::cout << "Using general segment-based encoder for J=" << J << std::endl;
            solveWithGeneralEncoder(output_filename);
        }
    }

private:
    int scenario = 1, N, M, K, J, P = 0;
    std::vector<Point> start_points, end_points, popular_cells;
    std::vector<std::vector<int>> clauses;
    int total_variables = 0;

    // For general encoder
    int C_offset, H_offset, V_offset, Turn_offset, S_offset, aux_var_offset;

    // --- Variable mapping for General Encoder ---
    int var_C(int k, int c, int r) { return C_offset + k * N * M + r * N + c; }
    int var_H(int k, int c, int r) { return H_offset + k * (N - 1) * M + r * (N - 1) + c; }
    int var_V(int k, int c, int r) { return V_offset + k * N * (M - 1) + r * N + c; }
    int var_Turn(int k, int c, int r) { return Turn_offset + k * N * M + r * N + c; }
    int var_S(int k, int p, int t) { return S_offset + k * (N * M) * (J + 2) + p * (J + 2) + t; }

    // --------------------------- HIGH LEVEL ENCODER (NOW FOR J<=2) --------------------------
    void solveWithHighLevelEncoder(const std::string& output_filename) {
        std::cout << "Pre-computing all possible paths..." << std::endl;
        std::vector<MetroLine> all(K);
        for (int k = 0; k < K; ++k) {
            all[k] = generatePathsJ2(k);

            if (start_points[k] == end_points[k] && all[k].empty()) {
                all[k].push_back({"", {{start_points[k]}}});
            }

            if (all[k].empty()) {
                std::cout << "Line " << k << " has no possible paths. Problem is UNSAT." << std::endl;
                writeUnsat(output_filename); 
                return;
            }
        }
        std::cout << "Path pre-computation complete." << std::endl;

        int var = 1;
        std::vector<std::vector<int>> path_vars(K);
        for (int k = 0; k < K; ++k)
            for (size_t i = 0; i < all[k].size(); ++i)
                path_vars[k].push_back(var++);
        total_variables = var - 1;

        for (int k = 0; k < K; ++k) {
            addClause(path_vars[k]);
            for (size_t i = 0; i < path_vars[k].size(); ++i)
                for (size_t j = i + 1; j < path_vars[k].size(); ++j)
                    addClause({-path_vars[k][i], -path_vars[k][j]});
        }
        
        buildIntersectionConstraintsFast(all, path_vars);

        if (scenario == 2) {
            if (!buildPopularCellConstraints_PathBased(all, path_vars, output_filename)) {
                return;
            }
        }
        
        writeOutput(output_filename);
    }
    
    MetroLine generatePathsJ2(int k) {
        MetroLine valid_paths;
        std::set<std::string> unique_moves; 
        Point start = start_points[k];
        Point end = end_points[k];

        auto buildAndAddPath = [&](const std::vector<Point>& points) {
            Path p;
            std::set<Point> visited_cells;
            visited_cells.insert(points[0]);
            std::string current_moves = "";

            for (size_t i = 0; i < points.size() - 1; ++i) {
                Point from = points[i];
                Point to = points[i+1];
                if (from.y == to.y) { // Horizontal segment
                    int step = (from.x < to.x) ? 1 : -1;
                    char move_char = (step == 1) ? 'R' : 'L';
                    for (int x = from.x; x != to.x; x += step) {
                         if (!current_moves.empty()) current_moves += " ";
                        current_moves += move_char;
                        if (!visited_cells.insert({x + step, from.y}).second) return;
                    }
                } else if (from.x == to.x) { // Vertical segment
                    int step = (from.y < to.y) ? 1 : -1;
                    char move_char = (step == 1) ? 'D' : 'U';
                    for (int y = from.y; y != to.y; y += step) {
                        if (!current_moves.empty()) current_moves += " ";
                        current_moves += move_char;
                        if (!visited_cells.insert({from.x, y + step}).second) return;
                    }
                }
            }
            if (unique_moves.find(current_moves) == unique_moves.end()) {
                p.moves = current_moves;
                p.cells = visited_cells;
                valid_paths.push_back(p);
                unique_moves.insert(current_moves);
            }
        };

        if (start.x == end.x || start.y == end.y) {
            buildAndAddPath({start, end});
        } else if (J >= 1) {
            buildAndAddPath({start, {end.x, start.y}, end});
            buildAndAddPath({start, {start.x, end.y}, end});
        }

        if (J >= 2) {
            for (int c = 0; c < N; ++c) if (c != start.x && c != end.x) buildAndAddPath({start, {c, start.y}, {c, end.y}, end});
            for (int r = 0; r < M; ++r) if (r != start.y && r != end.y) buildAndAddPath({start, {start.x, r}, {end.x, r}, end});
        }
        std::cout << "  - Directly constructed " << valid_paths.size() << " paths for line " << k << " (J<=" << J << ")." << std::endl;
        return valid_paths;
    }

    void buildIntersectionConstraintsFast( const std::vector<MetroLine>& all, const std::vector<std::vector<int>>& path_vars) {
        std::cout << "Building intersection constraints using spatial index..." << std::endl;
        std::map<Point, std::vector<std::pair<int, int>>> spatial_index;
        for (int k = 0; k < K; ++k) for (size_t i = 0; i < all[k].size(); ++i) for (const auto& cell : all[k][i].cells) spatial_index[cell].push_back({k, i});
        for (const auto& pair : spatial_index) {
            const auto& paths_in_cell = pair.second;
            if (paths_in_cell.size() < 2) continue;
            for (size_t i = 0; i < paths_in_cell.size(); ++i) {
                for (size_t j = i + 1; j < paths_in_cell.size(); ++j) {
                    if (paths_in_cell[i].first != paths_in_cell[j].first) {
                        addClause({-path_vars[paths_in_cell[i].first][paths_in_cell[i].second], -path_vars[paths_in_cell[j].first][paths_in_cell[j].second]});
                    }
                }
            }
        }
    }

    bool buildPopularCellConstraints_PathBased(const std::vector<MetroLine>& all, const std::vector<std::vector<int>>& path_vars, const std::string& out_filename) {
        std::cout << "Building popular cell constraints..." << std::endl;
        for (auto &cell : popular_cells) {
            std::vector<int> clause;
            for (int k = 0; k < K; ++k) for (size_t i = 0; i < all[k].size(); ++i) if (all[k][i].cells.count(cell)) clause.push_back(path_vars[k][i]);
            if (clause.empty()) {
                std::cout << "Popular cell (" << cell.x << "," << cell.y << ") cannot be covered. Problem is UNSAT.\n";
                writeUnsat(out_filename);
                return false; 
            }
            addClause(clause);
        }
        return true; 
    }

    // --- GENERAL SEGMENT-BASED ENCODER ---
    void solveWithGeneralEncoder(const std::string& output_filename) {
        //variable mapping and offsets
        int current_var = 1;
        C_offset = current_var; current_var += K * N * M;
        H_offset = current_var; current_var += K * (N - 1) * M;
        V_offset = current_var; current_var += K * N * (M - 1);
        Turn_offset = current_var; current_var += K * N * M;
        S_offset = current_var; current_var += K * (N * M) * (J + 2);
        aux_var_offset = current_var;
        total_variables = aux_var_offset -1; // Will be increased by aux vars

        std::cout << "Building constraints for segment-based encoder..." << std::endl;
        
        buildPathConnectivityConstraints();
        buildUniquenessConstraints();
        buildTurnLimitConstraints();
        
        if (scenario == 2) {
            buildPopularCellConstraints_SegmentBased();
        }
        
        writeOutput(output_filename);
    }
    
    // Each line k must form a valid path from start_points[k] to end_points[k]
    void buildPathConnectivityConstraints() {
        for (int k = 0; k < K; ++k) {
            // Start and end cells must be part of the path
            addClause({var_C(k, start_points[k].x, start_points[k].y)});
            addClause({var_C(k, end_points[k].x, end_points[k].y)});

            for (int r = 0; r < M; ++r) {
                for (int c = 0; c < N; ++c) {
                    int C_kcr = var_C(k, c, r);
                    std::vector<int> segments;
                    if (c > 0)   segments.push_back(var_H(k, c - 1, r));
                    if (c < N-1) segments.push_back(var_H(k, c, r));    
                    if (r > 0)   segments.push_back(var_V(k, c, r - 1));
                    if (r < M-1) segments.push_back(var_V(k, c, r));    
                    
                    // A cell is occupied iff at least one adjacent segment is used
                    if(!segments.empty()){
                        std::vector<int> clause_C_implies_segs = {-C_kcr};
                        clause_C_implies_segs.insert(clause_C_implies_segs.end(), segments.begin(), segments.end());
                        addClause(clause_C_implies_segs);
                    }
                    for (int seg : segments) addClause({-seg, C_kcr});
                    
                    Point current = {c, r};
                    bool is_terminal = (current == start_points[k] || current == end_points[k]);

                    if (is_terminal) { // Terminals must have degree 1
                        addClause(segments); // At least one
                        for (size_t i = 0; i < segments.size(); ++i)
                            for (size_t j = i + 1; j < segments.size(); ++j)
                                addClause({-segments[i], -segments[j]});
                    } else { // Intermediate cells have degree 0 or 2
                        // If not occupied, degree is 0
                        for (int seg : segments) addClause({C_kcr, -seg});
                        
                        // If occupied, degree is 2
                        // AT MOST 2: for any 3 segments s_i, s_j, s_l: -C V -s_i V -s_j V -s_l
                        if (segments.size() >= 3)
                            for (size_t i = 0; i < segments.size(); ++i)
                                for (size_t j = i + 1; j < segments.size(); ++j)
                                    for (size_t l = j + 1; l < segments.size(); ++l)
                                        addClause({-C_kcr, -segments[i], -segments[j], -segments[l]});

                        // aux_ij <=> s_i AND s_j. Then we state C => OR(all aux_ij).
                        if (segments.size() >= 2) {
                            std::vector<int> at_least_two_clause = {-C_kcr};
                            for (size_t i = 0; i < segments.size(); ++i) {
                                for (size_t j = i + 1; j < segments.size(); ++j) {
                                    int s_i = segments[i];
                                    int s_j = segments[j];
                                    int aux_pair_var = ++total_variables; // aux <=> s_i AND s_j
                                    
                                    // aux => s_i AND s_j  (encoded as -aux V s_i, -aux V s_j)
                                    addClause({-aux_pair_var, s_i});
                                    addClause({-aux_pair_var, s_j});

                                    // s_i AND s_j => aux (encoded as -s_i V -s_j V aux)
                                    addClause({-s_i, -s_j, aux_pair_var});
                                    
                                    at_least_two_clause.push_back(aux_pair_var);
                                }
                            }
                            addClause(at_least_two_clause);
                        }
                    }
                }
            }
        }
    }

    // No two lines can occupy the same cell
    void buildUniquenessConstraints() {
        for (int r = 0; r < M; ++r) {
            for (int c = 0; c < N; ++c) {
                for (int k1 = 0; k1 < K; ++k1) {
                    for (int k2 = k1 + 1; k2 < K; ++k2) {
                        addClause({-var_C(k1, c, r), -var_C(k2, c, r)});
                    }
                }
            }
        }
    }
    
    // Each line must have at most J turns
    void buildTurnLimitConstraints() {
        for (int k = 0; k < K; ++k) {
            std::vector<int> turn_vars_for_k;
            for (int r = 0; r < M; ++r) {
                for (int c = 0; c < N; ++c) {
                    int T_kcr = var_Turn(k, c, r);
                    turn_vars_for_k.push_back(T_kcr);
                    
                    std::vector<int> H_segs, V_segs;
                    if (c > 0) H_segs.push_back(var_H(k, c - 1, r));
                    if (c < N-1) H_segs.push_back(var_H(k, c, r));
                    if (r > 0) V_segs.push_back(var_V(k, c, r - 1));
                    if (r < M-1) V_segs.push_back(var_V(k, c, r));

                    if (H_segs.empty() || V_segs.empty()) {
                        addClause({-T_kcr}); continue;
                    }
                    
                    int H_active = ++total_variables;
                    int V_active = ++total_variables;

                    std::vector<int> H_or = {-H_active}; H_or.insert(H_or.end(), H_segs.begin(), H_segs.end());
                    addClause(H_or);
                    for(int s : H_segs) addClause({-s, H_active});

                    std::vector<int> V_or = {-V_active}; V_or.insert(V_or.end(), V_segs.begin(), V_segs.end());
                    addClause(V_or);
                    for(int s : V_segs) addClause({-s, V_active});

                    addClause({-T_kcr, H_active});
                    addClause({-T_kcr, V_active});
                    addClause({T_kcr, -H_active, -V_active});
                }
            }

            int num_cells = N * M;
            for (int p = 0; p < num_cells; ++p) {
                for (int t = 1; t <= J + 1; ++t) {
                    if (p == 0) {
                        if (t == 1) addClause({-var_S(k,p,t), turn_vars_for_k[p]}), addClause({var_S(k,p,t), -turn_vars_for_k[p]});
                        else addClause({-var_S(k, p, t)});
                    } else {
                        int s_p_t = var_S(k, p, t);
                        int s_prev_t = var_S(k, p - 1, t);
                        int s_prev_t_minus_1 = (t > 1) ? var_S(k, p - 1, t - 1) : 0;

                        if (t == 1) { // S(p,1) <=> S(p-1,1) OR T(p)
                             addClause({-s_p_t, s_prev_t, turn_vars_for_k[p]});
                             addClause({s_p_t, -s_prev_t});
                             addClause({s_p_t, -turn_vars_for_k[p]});
                        } else { // S(p,t) <=> S(p-1,t) OR (T(p) AND S(p-1, t-1))
                            int aux = ++total_variables; // aux <=> T(p) AND S(p-1, t-1)
                            addClause({-aux, turn_vars_for_k[p]});
                            addClause({-aux, s_prev_t_minus_1});
                            addClause({aux, -turn_vars_for_k[p], -s_prev_t_minus_1});
                            
                            addClause({-s_p_t, s_prev_t, aux});
                            addClause({s_p_t, -s_prev_t});
                            addClause({s_p_t, -aux});
                        }
                    }
                }
            }
            if (J + 1 < (J + 2)) addClause({-var_S(k, num_cells - 1, J + 1)});
        }
    }

    // Each popular cell must be visited by at least one line
    void buildPopularCellConstraints_SegmentBased() {
        for (const auto& cell : popular_cells) {
            std::vector<int> clause;
            for (int k = 0; k < K; ++k) {
                clause.push_back(var_C(k, cell.x, cell.y));
            }
            if (!clause.empty()) addClause(clause);
        }
    }

    void addClause(const std::vector<int>& c) { clauses.push_back(c); }
    
    void writeOutput(const std::string& fn) {
        std::ofstream f(fn);
        if (!f) throw std::runtime_error("Could not open output file " + fn);
        f << "p cnf " << total_variables << " " << clauses.size() << "\n";
        for(const auto& c : clauses) { for(int lit : c) f << lit << " "; f << "0\n"; }
        std::cout << "Wrote " << total_variables << " variables and " << clauses.size() << " clauses to " << fn << std::endl;
    }

    void writeUnsat(const std::string& fn) {
        std::ofstream f(fn); if (!f) throw std::runtime_error("Could not open output file " + fn);
        f << "p cnf 1 2\n1 0\n-1 0\n";
        std::cout << "Wrote trivial UNSAT formula to " << fn << std::endl;
    }
};


int main(int argc, char* argv[]) {
    if(argc != 3) { std::cerr << "Usage: " << argv[0] << " input.city output.satinput\n"; return 1; }
    try {
        MetroEncoder e;
        e.readInput(argv[1]);
        e.solve(argv[2]);
    } catch(const std::exception& e) {
        std::cerr << "An unexpected error occurred: " << e.what() << "\n";
        return 1;
    }
    return 0;
}