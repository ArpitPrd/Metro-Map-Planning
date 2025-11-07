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

// --- END: CONSTRUCTIVE PATH GENERATORS ---

int main(int argc, char *argv[]) {
    if (argc != 4) {
        cerr << "Usage: " << argv[0] << " <CITY_FILE> <SATOUTPUT_FILE> <METROMAP_FILE>\n";
        return 1;
    }
    string city_file = argv[1], satoutput_file = argv[2], metromap_file = argv[3];

    ifstream city(city_file);
    if (!city.is_open()) {
        cerr << "Error: Could not open city file " << city_file << "\n"; return 1;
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
        cerr << "Error: Could not open SAT output file " << satoutput_file << "\n"; return 1;
    }
    string word;
    sat >> word;
    ofstream fout(metromap_file);
    if (!fout.is_open()) {
        cerr << "Error: Could not open output file " << metromap_file << "\n"; return 1;
    }
    
    if (word != "SAT") {
        fout << "0\n";
        return 0;
    }
    
    vector<int> vals;
    int v;
    while (sat >> v) { if (v > 0) vals.push_back(v); }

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
            all[k] = generatePathsJ2(start[k], end[k], N, M, J);
            if (start[k] == end[k] && all[k].empty()) {
                all[k].push_back({"", {{start[k]}}});
            }
        }

        map<int, bool> assignment;
        for (int x : vals) assignment[x] = true;

        int var = 1;
        for (int k = 0; k < K; k++) {
            bool found = false;
            for (size_t i = 0; i < all[k].size(); ++i) {
                if (assignment[var + i]) {
                    if(all[k][i].moves.empty() && !(start[k] == end[k])) {
                         fout << " 0\n";
                    } else if (start[k] == end[k]) {
                         fout << "0\n";
                    }
                    else {
                        fout << all[k][i].moves << " 0\n";
                    }
                    found = true;
                    break;
                }
            }
            if (!found) {
                fout << " 0\n"; 
            }
            var += all[k].size();
        }
        return 0;
    }

    // --- DECODING FOR SEGMENT-BASED ENCODER ---
    int C_offset = 1;
    int H_offset = C_offset + K * N * M;
    int V_offset = H_offset + K * (N - 1) * M;
    
    auto var_H = [&](int k, int c, int r) { return H_offset + k * (N - 1) * M + r * (N - 1) + c; };
    auto var_V = [&](int k, int c, int r) { return V_offset + k * N * (M - 1) + r * N + c; };

    set<int> true_vars;
    for(int val : vals) true_vars.insert(val);

    for (int k = 0; k < K; ++k) {
        if (start[k] == end[k]) {
            fout << "0\n";
            continue;
        }

        string moves = "";
        Point current = start[k];
        Point prev = {-1, -1};

        while (!(current == end[k])) {
            bool moved = false;
            
            // Try Right
            if (current.x < N - 1 && !moved) {
                Point next = {current.x + 1, current.y};
                if (!(next == prev) && true_vars.count(var_H(k, current.x, current.y))) {
                    if (!moves.empty()) moves += " "; moves += "R";
                    prev = current; current = next; moved = true;
                }
            }
            // Try Left
            if (current.x > 0 && !moved) {
                Point next = {current.x - 1, current.y};
                 if (!(next == prev) && true_vars.count(var_H(k, current.x - 1, current.y))) {
                    if (!moves.empty()) moves += " "; moves += "L";
                    prev = current; current = next; moved = true;
                }
            }
            // Try Down
            if (current.y < M - 1 && !moved) {
                Point next = {current.x, current.y + 1};
                if (!(next == prev) && true_vars.count(var_V(k, current.x, current.y))) {
                    if (!moves.empty()) moves += " "; moves += "D";
                    prev = current; current = next; moved = true;
                }
            }
            // Try Up
            if (current.y > 0 && !moved) {
                Point next = {current.x, current.y - 1};
                if (!(next == prev) && true_vars.count(var_V(k, current.x, current.y - 1))) {
                    if (!moves.empty()) moves += " "; moves += "U";
                    prev = current; current = next; moved = true;
                }
            }
            if (!moved) break; 
        }
        fout << moves << " 0\n";
    }
    
    return 0;
}