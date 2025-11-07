#include <iostream>
#include <vector>
#include <string>
#include <set>
#include <map>
#include <fstream>
#include <algorithm>

using namespace std;

// Represents a point on the grid
struct Point {
    int x, y;
    bool operator<(const Point &o) const { return (y == o.y) ? x < o.x : y < o.y; }
    bool operator==(const Point &o) const { return x == o.x && y == o.y; }
};

// Represents a potential path for a metro line
struct Path {
    string moves;
    set<Point> cells;
};
using MetroLine = vector<Path>;

// --- START: CONSTRUCTIVE PATH GENERATORS (MIRRORED FROM ENCODER) ---

/**
 * @brief Generates paths with up to 2 turns (J <= 2).
 */
MetroLine generatePathsJ2(Point start, Point end, int N, int M, int J) {
    MetroLine valid_paths;
    std::set<std::string> unique_moves;
    auto buildAndAddPath = [&](const std::vector<Point>& points) {
        Path p;
        std::set<Point> visited_cells;
        visited_cells.insert(points[0]);
        for (size_t i = 0; i < points.size() - 1; ++i) {
            Point from = points[i];
            Point to = points[i + 1];
            if (from.y == to.y) { // Horizontal move
                int step = (from.x < to.x) ? 1 : -1;
                char move_char = (step == 1) ? 'R' : 'L';
                for (int x = from.x; x != to.x; x += step) {
                    if (!p.moves.empty()) p.moves += ' ';
                    p.moves += move_char;
                    if (!visited_cells.insert({x + step, from.y}).second) return; // Self-intersection
                }
            } else if (from.x == to.x) { // Vertical move
                int step = (from.y < to.y) ? 1 : -1;
                char move_char = (step == 1) ? 'D' : 'U';
                for (int y = from.y; y != to.y; y += step) {
                    if (!p.moves.empty()) p.moves += ' ';
                    p.moves += move_char;
                    if (!visited_cells.insert({from.x, y + step}).second) return; // Self-intersection
                }
            }
        }
        if (unique_moves.find(p.moves) == unique_moves.end()) {
            p.cells = visited_cells;
            valid_paths.push_back(p);
            unique_moves.insert(p.moves);
        }
    };

    if (start.x == end.x || start.y == end.y) { // 0 turns
        buildAndAddPath({start, end});
    } else if (J >= 1) { // 1 turn
        buildAndAddPath({start, {end.x, start.y}, end});
        buildAndAddPath({start, {start.x, end.y}, end});
    }

    if (J >= 2) { // 2 turns
        for (int c = 0; c < N; ++c) if (c != start.x && c != end.x) buildAndAddPath({start, {c, start.y}, {c, end.y}, end});
        for (int r = 0; r < M; ++r) if (r != start.y && r != end.y) buildAndAddPath({start, {start.x, r}, {end.x, r}, end});
    }
    return valid_paths;
}

/**
 * @brief Generates paths with up to 3 turns (J <= 3).
 */
MetroLine generatePathsJ3(Point start, Point end, int N, int M, int J) {
    MetroLine valid_paths = generatePathsJ2(start, end, N, M, J);
    std::set<std::string> unique_moves;
    for (const auto& p : valid_paths) unique_moves.insert(p.moves);

    auto buildAndAddPath = [&](const std::vector<Point>& points) {
        for(const auto& pt : points) if (pt.x < 0 || pt.x >= N || pt.y < 0 || pt.y >= M) return;
        Path p;
        std::set<Point> visited_cells;
        visited_cells.insert(points[0]);
        for (size_t i = 0; i < points.size() - 1; ++i) {
            Point from = points[i];
            Point to = points[i+1];
            if (from.y == to.y) { // Horizontal move
                int step = (from.x < to.x) ? 1 : -1;
                char move_char = (step == 1) ? 'R' : 'L';
                for (int x = from.x; x != to.x; x += step) {
                    if (!p.moves.empty()) p.moves += ' ';
                    p.moves += move_char;
                    if (!visited_cells.insert({x + step, from.y}).second) return;
                }
            } else if (from.x == to.x) { // Vertical move
                int step = (from.y < to.y) ? 1 : -1;
                char move_char = (step == 1) ? 'D' : 'U';
                for (int y = from.y; y != to.y; y += step) {
                    if (!p.moves.empty()) p.moves += ' ';
                    p.moves += move_char;
                    if (!visited_cells.insert({from.x, y + step}).second) return;
                }
            } else return; // Not an orthogonal path
        }
        if (unique_moves.find(p.moves) == unique_moves.end()) {
            p.cells = visited_cells;
            valid_paths.push_back(p);
            unique_moves.insert(p.moves);
        }
    };
    
    // 3-turn paths
    for (int pivot_col = 0; pivot_col < N; ++pivot_col) {
        for (int pivot_row = 0; pivot_row < M; ++pivot_row) {
            buildAndAddPath({start, {pivot_col, start.y}, {pivot_col, pivot_row}, {end.x, pivot_row}, end});
            buildAndAddPath({start, {start.x, pivot_row}, {pivot_col, pivot_row}, {pivot_col, end.y}, end});
        }
    }
    return valid_paths;
}
// --- END: CONSTRUCTIVE PATH GENERATORS ---

int main(int argc, char *argv[]) {
    if (argc != 4) {
        cerr << "Usage: " << argv[0] << " <CITY_FILE> <SATOUTPUT_FILE> <METROMAP_FILE>\n";
        return 1;
    }
    string city_file = argv[1], satoutput_file = argv[2], metromap_file = argv[3];

    ifstream city(city_file);
    if (!city.is_open()) {
        cerr << "Error: Could not open city file " << city_file << "\n";
        return 1;
    }
    int scenario;
    city >> scenario;
    int N, M, K, J, P = 0;
    if (scenario == 1) city >> N >> M >> K >> J;
    else city >> N >> M >> K >> J >> P;
    vector<Point> start(K), end(K);
    for (int i = 0; i < K; i++) city >> start[i].x >> start[i].y >> end[i].x >> end[i].y;

    ifstream sat(satoutput_file);
    if (!sat.is_open()) {
        cerr << "Error: Could not open SAT output file " << satoutput_file << "\n";
        return 1;
    }
    string word;
    sat >> word;
    ofstream fout(metromap_file);
    if (!fout.is_open()) {
        cerr << "Error: Could not open output file " << metromap_file << "\n";
        return 1;
    }
    
    // If UNSAT, output a single 0 and exit.
    if (word != "SAT") {
        fout << "0\n";
        return 0;
    }
    
    vector<int> vals;
    int v;
    while (sat >> v) {
        if (v != 0) vals.push_back(v);
    }

    bool use_high_level_decoder = false;
    if (J <= 1) {
        use_high_level_decoder = true;
    } else if (J == 2) {
        long long n_plus_m = N + M;
        long long estimated_complexity = (long long)K * n_plus_m * n_plus_m;
        long long memory_threshold = 2000000;
        if (estimated_complexity <= memory_threshold) {
            use_high_level_decoder = true;
        }
    }

    if (use_high_level_decoder) {
        // --- DECODING FOR PATH-BASED ENCODER ---
        vector<MetroLine> all(K);
        for (int k = 0; k < K; k++) {
            // This decoder path is only taken for J <= 2, so generatePathsJ2 is always correct.
            all[k] = generatePathsJ2(start[k], end[k], N, M, J);
            if (start[k] == end[k] && all[k].empty()) {
                all[k].push_back({"", {{start[k]}}});
            }
        }

        vector<int> assignment(vals.size() + 2, 0);
        for (int x : vals) {
            if (x > 0 && x < (int)assignment.size()) assignment[x] = 1;
        }

        int var = 1;
        for (int k = 0; k < K; k++) {
            bool found = false;
            for (size_t i = 0; i < all[k].size(); ++i) {
                if (var + i < assignment.size() && assignment[var + i]) {
                    fout << all[k][i].moves << " 0\n";
                    found = true;
                    break;
                }
            }
            if (!found) {
                fout << " 0\n"; // No path selected for this line, output empty path
            }
            var += all[k].size();
        }
        return 0;
    }

    // --- DECODING FOR SEGMENT-BASED ENCODER ---
    map<Point, vector<Point>> adj[K];
    const int H_VARS_TOTAL = (N - 1) * M * K;
    const int V_VARS_TOTAL = N * (M - 1) * K;

    for (int val : vals) {
        if (val <= 0) continue;
        if (val <= H_VARS_TOTAL) {
            int index = val - 1;
            int h_vars_per_line = (N - 1) * M;
            int k = index / h_vars_per_line;
            int remainder = index % h_vars_per_line;
            int j = remainder / (N - 1);
            int i = remainder % (N - 1);
            adj[k][{i, j}].push_back({i + 1, j});
            adj[k][{i + 1, j}].push_back({i, j});
        } else if (val <= H_VARS_TOTAL + V_VARS_TOTAL) {
            int index = val - H_VARS_TOTAL - 1;
            int v_vars_per_line = N * (M - 1);
            int k = index / v_vars_per_line;
            int remainder = index % v_vars_per_line;
            int j = remainder / N;
            int i = remainder % N;
            adj[k][{i, j}].push_back({i, j + 1});
            adj[k][{i, j + 1}].push_back({i, j});
        }
    }

    for (int k = 0; k < K; k++) {
        if (start[k] == end[k]) {
            fout << " 0\n";
            continue;
        }
        string moves = "";
        Point current = start[k];
        set<Point> visited;
        visited.insert(current);
        while (!(current == end[k])) {
            bool moved = false;
            if (adj[k].count(current)) {
                for (const auto& next : adj[k].at(current)) {
                    if (visited.find(next) == visited.end()) {
                        char move_char;
                        if (next.x > current.x) move_char = 'R';
                        else if (next.x < current.x) move_char = 'L';
                        else if (next.y > current.y) move_char = 'D';
                        else move_char = 'U';

                        if (!moves.empty()) moves += ' ';
                        moves += move_char;
                        
                        current = next;
                        visited.insert(current);
                        moved = true;
                        break;
                    }
                }
            }
            if (!moved) {
                moves = ""; // Path reconstruction failed, treat as empty
                break;
            }
        }
        fout << moves << " 0\n";
    }
    return 0;
}
