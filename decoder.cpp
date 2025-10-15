#include <bits/stdc++.h>
using namespace std;

struct Point {
    int x, y;
    bool operator<(const Point &o) const {
        return (y == o.y) ? x < o.x : y < o.y;
    }
};

struct Path {
    string moves;
    set<Point> cells;
};
using MetroLine = vector<Path>;

struct BFSState {
    Point pos;
    string moves;
    int turns;
    char last_dir;
};

// Generate all valid paths for a metro line given start/end and J-turn constraint
MetroLine generatePaths(Point s, Point e, int N, int M, int J) {
    queue<BFSState> q;
    q.push({s, "", 0, ' '});
    MetroLine res;

    while (!q.empty()) {
        auto cur = q.front();
        q.pop();

        if (cur.pos.x == e.x && cur.pos.y == e.y) {
            Path p;
            p.moves = cur.moves;
            Point t = s;
            p.cells.insert(t);
            for (char m : p.moves) {
                if (m == 'R') t.x++;
                else if (m == 'L') t.x--;
                else if (m == 'D') t.y++;
                else if (m == 'U') t.y--;
                p.cells.insert(t);
            }
            res.push_back(p);
            continue;
        }

        const int dx[4] = {1, -1, 0, 0};
        const int dy[4] = {0, 0, 1, -1};
        const char mc[4] = {'R', 'L', 'D', 'U'};
        const char md[4] = {'H', 'H', 'V', 'V'};

        for (int i = 0; i < 4; i++) {
            Point np = {cur.pos.x + dx[i], cur.pos.y + dy[i]};
            if (np.x < 0 || np.y < 0 || np.x >= N || np.y >= M) continue;

            int nt = cur.turns;
            if (cur.last_dir != ' ' && cur.last_dir != md[i]) nt++;
            if (nt > J) continue;

            if (!cur.moves.empty()) {
                char last = cur.moves.back();
                if ((last == 'L' && mc[i] == 'R') ||
                    (last == 'R' && mc[i] == 'L') ||
                    (last == 'U' && mc[i] == 'D') ||
                    (last == 'D' && mc[i] == 'U'))
                    continue;
            }

            q.push({np, cur.moves + mc[i], nt, md[i]});
        }
    }

    return res;
}

int main(int argc, char *argv[]) {
    if (argc != 4) {
        cerr << "Usage: " << argv[0] << " <CITY_FILE> <SATOUTPUT_FILE> <METROMAP_FILE>\n";
        return 1;
    }

    string city_file = argv[1];
    string satoutput_file = argv[2];
    string metromap_file = argv[3];

    ifstream city(city_file);
    if (!city.is_open()) {
        cerr << "Error: Could not open city file " << city_file << "\n";
        return 1;
    }

    int scenario;
    city >> scenario;

    int N, M, K, J;
    int P = 0;

    if (scenario == 1)
        city >> N >> M >> K >> J;
    else
        city >> N >> M >> K >> J >> P;

    vector<Point> start(K), end(K);
    for (int i = 0; i < K; i++)
        city >> start[i].x >> start[i].y >> end[i].x >> end[i].y;

    if (scenario == 2) {
        vector<Point> pop(P);
        for (int i = 0; i < P; i++)
            city >> pop[i].x >> pop[i].y;
    }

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

    if (word != "SAT") {
        fout << "0\n";
        return 0;
    }

    vector<int> vals;
    int v;
    while (sat >> v)
        if (v != 0) vals.push_back(v);

    // reconstruct J<=2 case
    if (J <= 2) {
        vector<MetroLine> all(K);
        for (int k = 0; k < K; k++)
            all[k] = generatePaths(start[k], end[k], N, M, J);

        vector<int> assignment(vals.size() + 1, 0);
        for (int x : vals)
            if (x > 0 && x < (int)assignment.size()) assignment[x] = 1;

        int var = 1;
        for (int k = 0; k < K; k++) {
            bool found = false;
            for (size_t i = 0; i < all[k].size(); ++i) {
                if (assignment[var + i]) {
                    fout << all[k][i].moves << "0\n";
                    found = true;
                    break;
                }
            }
            var += all[k].size();
            if (!found) fout << "0\n";
        }
        return 0;
    }

    // for J>=3: output placeholder (segment-based decoding can be added later)
    fout << "0\n";
    return 0;
}
