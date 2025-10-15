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

struct Point {
    int x, y;
    bool operator<(const Point& other) const {
        return (y == other.y) ? x < other.x : y < other.y;
    }
    bool operator==(const Point& other) const {
        return x == other.x && y == other.y;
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
    char last_dir;
};

class MetroEncoder {
public:
    void readInput(const std::string& filename) {
        std::ifstream inFile(filename);
        if (!inFile) throw std::runtime_error("Could not open " + filename);
        inFile >> scenario;
        if (scenario == 1) inFile >> N >> M >> K >> J;
        else if (scenario == 2) inFile >> N >> M >> K >> J >> P;
        else throw std::runtime_error("Unknown scenario");
        start_points.resize(K); end_points.resize(K);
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
        if (J <= 2) solveWithHighLevelEncoder(output_filename);
        else solveWithGeneralEncoder(output_filename);
    }

private:
    int scenario = 1, N, M, K, J, P = 0;
    std::vector<Point> start_points, end_points, popular_cells;
    std::vector<std::vector<int>> clauses;
    int total_variables = 0;

    // --------------------------- HIGH LEVEL ENCODER --------------------------
    void solveWithHighLevelEncoder(const std::string& output_filename) {
        std::vector<MetroLine> all(K);
        for (int k = 0; k < K; ++k) {
            all[k] = generatePathsForLine(k, J);
            if (all[k].empty()) { writeUnsat(output_filename); return; }
        }

        if (J == 0) { solveJ0(all, output_filename); return; }

        int var = 1;
        std::vector<std::vector<int>> path_vars(K);
        for (int k = 0; k < K; ++k)
            for (size_t i = 0; i < all[k].size(); ++i)
                path_vars[k].push_back(var++);
        total_variables = var - 1;

        // each metro chooses one path
        for (int k = 0; k < K; ++k) {
            addClause(path_vars[k]);
            for (size_t i = 0; i < path_vars[k].size(); ++i)
                for (size_t j = i + 1; j < path_vars[k].size(); ++j)
                    addClause({-path_vars[k][i], -path_vars[k][j]});
        }
        // disallow intersection
        for (int k1 = 0; k1 < K; ++k1)
            for (int k2 = k1 + 1; k2 < K; ++k2)
                for (size_t i = 0; i < all[k1].size(); ++i)
                    for (size_t j = 0; j < all[k2].size(); ++j)
                        if (pathsIntersect(all[k1][i], all[k2][j]))
                            addClause({-path_vars[k1][i], -path_vars[k2][j]});

        if (scenario == 2)
            buildPopularCellConstraints_PathBased(all, path_vars, output_filename);

        writeOutput(output_filename);
    }

    MetroLine generatePathsForLine(int k, int max_turns) {
        MetroLine res;
        std::queue<BFSState> q;
        q.push({start_points[k], "", 0, ' '});
        while (!q.empty()) {
            auto cur = q.front(); q.pop();
            if (cur.pos == end_points[k]) {
                Path p; p.moves = cur.moves;
                Point t = start_points[k]; p.cells.insert(t);
                for (char m : cur.moves) {
                    if (m=='R') t.x++; else if(m=='L')t.x--;
                    else if(m=='D')t.y++; else if(m=='U')t.y--;
                    p.cells.insert(t);
                }
                res.push_back(p); continue;
            }
            const int dx[4]={1,-1,0,0}, dy[4]={0,0,1,-1};
            const char mc[4]={'R','L','D','U'}, md[4]={'H','H','V','V'};
            for (int i=0;i<4;i++){
                Point np={cur.pos.x+dx[i],cur.pos.y+dy[i]};
                if (np.x<0||np.y<0||np.x>=N||np.y>=M) continue;
                int nt=cur.turns;
                if(cur.last_dir!=' '&&cur.last_dir!=md[i]) nt++;
                if(nt>max_turns) continue;
                if(!cur.moves.empty()){
                    char last=cur.moves.back();
                    if((last=='L'&&mc[i]=='R')||(last=='R'&&mc[i]=='L')||
                       (last=='U'&&mc[i]=='D')||(last=='D'&&mc[i]=='U')) continue;
                }
                q.push({np,cur.moves+mc[i],nt,md[i]});
            }
        }
        return res;
    }

    bool pathsIntersect(const Path&a,const Path&b)const{
        for(auto&c:a.cells) if(b.cells.count(c)) return true;
        return false;
    }

    void solveJ0(const std::vector<MetroLine>& all,const std::string& out){
        for(int i=0;i<K;i++) for(int j=i+1;j<K;j++)
            if(pathsIntersect(all[i][0],all[j][0])){writeUnsat(out);return;}
        std::ofstream f(out.substr(0,out.find_last_of('.'))+".metromap");
        for(int k=0;k<K;k++) f<<all[k][0].moves<<"0\n";
    }

    void buildPopularCellConstraints_PathBased(
        const std::vector<MetroLine>& all,
        const std::vector<std::vector<int>>& path_vars,
        const std::string& out)
    {
        for (auto &cell : popular_cells) {
            std::vector<int> clause;
            for (int k = 0; k < K; ++k)
                for (size_t i = 0; i < all[k].size(); ++i)
                    if (all[k][i].cells.count(cell))
                        clause.push_back(path_vars[k][i]);
            if (clause.empty()) {
                std::cout << "Popular cell (" << cell.x << "," << cell.y << ") cannot be covered. Problem is UNSAT.\n";
                writeUnsat(out);
                exit(0); // <-- immediately stop program
            }
            addClause(clause);
        }
    }

    // --------------------------- GENERAL ENCODER -----------------------------
    int var_h(int i,int j,int k)const{return 1+(k*(N-1)*M)+(j*(N-1))+i;}
    int var_v(int i,int j,int k)const{int h=(N-1)*M*K;return h+1+(k*N*(M-1))+(j*N)+i;}
    int var_occ(int i,int j,int k)const{
        int h=(N-1)*M*K,v=N*(M-1)*K;return h+v+1+(k*N*M)+(j*N)+i;
    }

    void solveWithGeneralEncoder(const std::string& output_filename) {
        buildPathConnectivityConstraints();
        buildUniquenessConstraints();
        if (scenario == 2) buildPopularCellConstraints_SegmentBased();
        int h=(N-1)*M*K,v=N*(M-1)*K,o=N*M*K;
        total_variables=h+v+o;
        writeOutput(output_filename);
    }

    void buildPathConnectivityConstraints(){
        for(int k=0;k<K;k++)
            for(int j=0;j<M;j++)
                for(int i=0;i<N;i++){
                    std::vector<int> nb;
                    if(i>0)nb.push_back(var_h(i-1,j,k));
                    if(i<N-1)nb.push_back(var_h(i,j,k));
                    if(j>0)nb.push_back(var_v(i,j-1,k));
                    if(j<M-1)nb.push_back(var_v(i,j,k));
                    if(!nb.empty())addClause(nb);
                }
    }

    void buildUniquenessConstraints(){
        for(int j=0;j<M;j++)
            for(int i=0;i<N;i++)
                for(int k1=0;k1<K;k1++)
                    for(int k2=k1+1;k2<K;k2++)
                        addClause({-var_occ(i,j,k1),-var_occ(i,j,k2)});
    }

    void buildPopularCellConstraints_SegmentBased(){
        for(auto&cell:popular_cells){
            std::vector<int> clause;
            for(int k=0;k<K;k++) clause.push_back(var_occ(cell.x,cell.y,k));
            addClause(clause);
        }
    }

    // --------------------------- UTILITIES ----------------------------------
    void addClause(const std::vector<int>& c){clauses.push_back(c);}
    void writeOutput(const std::string& fn){
        std::ofstream f(fn);
        f<<"p cnf "<<total_variables<<" "<<clauses.size()<<"\n";
        for(auto&c:clauses){for(int lit:c)f<<lit<<" ";f<<"0\n";}
        std::cout<<"Wrote "<<clauses.size()<<" clauses.\n";
    }
    void writeUnsat(const std::string& fn){
        std::ofstream f(fn); f<<"p cnf 1 1\n1 0\n-1 0\n";
        std::cout<<"Wrote UNSAT formula.\n";
    }
};

int main(int argc,char*argv[]){
    if(argc!=3){std::cerr<<"Usage: "<<argv[0]<<" input.city output.satinput\n";return 1;}
    try{MetroEncoder e;e.readInput(argv[1]);e.solve(argv[2]);}
    catch(const std::exception&e){std::cerr<<"Error: "<<e.what()<<"\n";return 1;}
    return 0;
}
