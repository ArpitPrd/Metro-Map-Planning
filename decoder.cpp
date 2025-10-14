#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <utility>
#include <stdexcept>
#include <cmath>
#include <set>
#include <queue>
#include <algorithm>

// --- Data Structures (Must be identical to solver.cpp) ---

struct Point {
    int x, y;
    bool operator<(const Point& other) const {
        if (y != other.y) return y < other.y;
        return x < other.x;
    }
    bool operator==(const Point& other) const {
        return x == other.x && y == other.y;
    }
    bool operator!=(const Point& other) const {
        return x != other.x || y != other.y;
    }
};

struct Path {
    std::string moves;
    std::set<Point> cells;
};

using MetroLine = std::vector<Path>;

struct BFSState {
    Point pos;
    std::string moves;
    int turns;
    char last_dir; // 'H', 'V', or ' '
};


// A class to read a SAT solution and decode it into a metro map.
class MetroDecoder {
public:
    void readCityFile(const std::string& filename) {
        std::ifstream inFile(filename);
        if (!inFile) throw std::runtime_error("Error: Could not open city file " + filename);
        
        int scenario;
        inFile >> scenario >> N >> M >> K >> J;
        start_points.resize(K);
        end_points.resize(K);

        for (int k = 0; k < K; ++k) {
            inFile >> start_points[k].x >> start_points[k].y;
            inFile >> end_points[k].x >> end_points[k].y;
        }
        std::cout << "Read problem context: Grid(" << N << "x" << M << "), " << K << " lines, J=" << J << "." << std::endl;
    }

    void readSatOutput(const std::string& filename) {
        std::ifstream inFile(filename);
        if (!inFile) throw std::runtime_error("Error: Could not open SAT output file " + filename);

        std::string status;
        inFile >> status;

        if (status == "UNSAT") {
            is_satisfiable = false;
            return;
        }
        if (status != "SAT") {
            // Check for the special case of a J=0 deterministic UNSAT from our encoder
            std::string line;
            std::getline(inFile, line); // consume rest of the line
            std::getline(inFile, line);
            if (line.find("1 0") != std::string::npos) {
                 is_satisfiable = false;
                 return;
            }
            throw std::runtime_error("Error: Invalid SAT output format. Expected 'SAT' or 'UNSAT'.");
        }
        is_satisfiable = true;

        int literal;
        int max_var = 0;
        std::vector<int> literals;
        while (inFile >> literal && literal != 0) {
            literals.push_back(literal);
            if (std::abs(literal) > max_var) {
                max_var = std::abs(literal);
            }
        }

        solution.assign(max_var + 1, false);
        for (int lit : literals) {
            if (lit > 0) {
                solution[lit] = true;
            }
        }
        std::cout << "Successfully parsed SAT solution model for " << max_var << " variables." << std::endl;
    }

    void decodeAndWrite(const std::string& filename) {
        std::ofstream outFile(filename);
        if (!outFile) throw std::runtime_error("Error: Could not open output metromap file " + filename);

        if (!is_satisfiable) {
            outFile << "0" << std::endl;
            std::cout << "Problem was UNSATISFIABLE. Wrote '0' to " << filename << std::endl;
            return;
        }

        if (J <= 2) {
            std::cout << "Using high-level path-based decoder." << std::endl;
            decodeWithHighLevel(outFile);
        } else {
            std::cout << "Using general segment-based decoder." << std::endl;
            decodeWithGeneral(outFile);
        }

        std::cout << "Successfully wrote decoded paths to " << filename << std::endl;
    }

private:
    // Problem parameters
    int N, M, K, J;
    std::vector<Point> start_points;
    std::vector<Point> end_points;

    // SAT solution data
    bool is_satisfiable = false;
    std::vector<bool> solution;

    // --- High-Level Decoder (J <= 2) ---
    void decodeWithHighLevel(std::ofstream& outFile) {
        std::vector<MetroLine> allMetroLines(K);
        for (int k = 0; k < K; ++k) {
            allMetroLines[k] = generatePathsForLine(k, J);
        }

        int var_counter = 1;
        std::vector<std::vector<int>> path_vars(K);
        for (int k = 0; k < K; ++k) {
            for (size_t i = 0; i < allMetroLines[k].size(); ++i) {
                path_vars[k].push_back(var_counter++);
            }
        }

        for (int k = 0; k < K; ++k) {
            bool found_path = false;
            for (size_t i = 0; i < path_vars[k].size(); ++i) {
                int var = path_vars[k][i];
                if (var < solution.size() && solution[var]) {
                    outFile << allMetroLines[k][i].moves << "0" << std::endl;
                    found_path = true;
                    break;
                }
            }
            if (!found_path) {
                 // This can happen if a line has only one path. The encoder might optimize and not create a variable.
                if (path_vars[k].size() == 1) {
                     outFile << allMetroLines[k][0].moves << "0" << std::endl;
                } else {
                    throw std::runtime_error("Error: Could not find chosen path for line " + std::to_string(k));
                }
            }
        }
    }

    MetroLine generatePathsForLine(int k, int max_turns); // Definition below

    // --- General Decoder (J > 2) ---
    void decodeWithGeneral(std::ofstream& outFile) {
        for (int k = 0; k < K; ++k) {
            outFile << reconstructPathGeneral(k) << "0" << std::endl;
        }
    }
    
    // Variable mapping for general decoder
    int var_h(int i, int j, int k) const { return 1 + (k * (N - 1) * M) + (j * (N - 1)) + i; }
    int var_v(int i, int j, int k) const; // Definition below

    std::string reconstructPathGeneral(int k); // Definition below
};

// --- Method Implementations ---

MetroLine MetroDecoder::generatePathsForLine(int k, int max_turns) {
    MetroLine valid_paths;
    std::queue<BFSState> q;
    q.push({start_points[k], "", 0, ' '});
    
    while (!q.empty()) {
        BFSState current = q.front();
        q.pop();

        if (current.pos == end_points[k]) {
            Path p;
            p.moves = current.moves;
            valid_paths.push_back(p);
            continue;
        }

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

int MetroDecoder::var_v(int i, int j, int k) const {
    int h_vars = (N - 1) * M * K;
    int v_vars_per_line = N * (M - 1);
    return h_vars + 1 + (k * v_vars_per_line) + (j * N) + i;
}

std::string MetroDecoder::reconstructPathGeneral(int k) {
    std::string path = "";
    Point current_pos = start_points[k];
    Point prev_pos = {-1, -1};

    while (current_pos != end_points[k]) {
        int i = current_pos.x;
        int j = current_pos.y;
        bool found_move = false;

        // Try R
        if (i < N - 1 && !(prev_pos.x == i + 1 && prev_pos.y == j)) {
            int h_var = var_h(i, j, k);
            if (h_var < solution.size() && solution[h_var]) {
                path += 'R';
                prev_pos = current_pos;
                current_pos = {i + 1, j};
                found_move = true;
            }
        }
        // Try L
        if (!found_move && i > 0 && !(prev_pos.x == i - 1 && prev_pos.y == j)) {
            int h_var = var_h(i - 1, j, k);
            if (h_var < solution.size() && solution[h_var]) {
                path += 'L';
                prev_pos = current_pos;
                current_pos = {i - 1, j};
                found_move = true;
            }
        }
        // Try D
        if (!found_move && j < M - 1 && !(prev_pos.x == i && prev_pos.y == j + 1)) {
            int v_var = var_v(i, j, k);
            if (v_var < solution.size() && solution[v_var]) {
                path += 'D';
                prev_pos = current_pos;
                current_pos = {i, j + 1};
                found_move = true;
            }
        }
        // Try U
        if (!found_move && j > 0 && !(prev_pos.x == i && prev_pos.y == j - 1)) {
            int v_var = var_v(i, j - 1, k);
            if (v_var < solution.size() && solution[v_var]) {
                path += 'U';
                prev_pos = current_pos;
                current_pos = {i, j - 1};
                found_move = true;
            }
        }

        if (!found_move) {
            throw std::runtime_error("Error: Could not find next move for line " + std::to_string(k) + " at (" + std::to_string(i) + "," + std::to_string(j) + ").");
        }
    }
    return path;
}


int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::cerr << "Usage: " << argv[0] << " <input.city> <input.satoutput> <output.metromap>" << std::endl;
        return 1;
    }

    std::string city_filename = argv[1];
    std::string sat_filename = argv[2];
    std::string map_filename = argv[3];

    try {
        MetroDecoder decoder;
        decoder.readCityFile(city_filename);
        decoder.readSatOutput(sat_filename);
        decoder.decodeAndWrite(map_filename);
    } catch (const std::exception& e) {
        std::cerr << "An error occurred: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}

