
#include "../header_files/route_manager.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <queue>
#include <algorithm>
#include <limits>
#include <cmath>
#include <cctype>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

using namespace std;

const double INF = numeric_limits<double>::infinity();

static double haversineKm(double lat1, double lon1, double lat2, double lon2) {
    double r = M_PI / 180.0;
    double a = sin((lat2-lat1)*r/2) * sin((lat2-lat1)*r/2) +
        cos(lat1*r) * cos(lat2*r) *
        sin((lon2-lon1)*r/2) * sin((lon2-lon1)*r/2);

    return 6371.0 * 2 * atan2(sqrt(a), sqrt(1-a));
}

static string toLowerStr(string s) {
    transform(s.begin(), s.end(), s.begin(),
        [](unsigned char c) { return tolower(c); });
    return s;
}

// Common Dijkstra and BFS for the normal graph
template <class Adj>
static pair<vector<string>, double> graphPath(
    const Adj& adj, const string& start, const string& end, bool bfs) {

    if (start == end) return {{start}, 0};

    unordered_map<string, string> parent;
    unordered_map<string, double> dist;
    queue<string> q;

    priority_queue<pair<double, string>,
        vector<pair<double, string>>,
        greater<pair<double, string>>> pq;

    if (bfs) q.push(start);
    else {
        dist[start] = 0;
        pq.push({0, start});
    }

    while (bfs ? !q.empty() : !pq.empty()) {
        string u;

        if (bfs) {
            u = q.front();
            q.pop();
        } else {
            auto current = pq.top();
            pq.pop();
            u = current.second;

            if (current.first > dist[u]) continue;
        }

        if (u == end) break;

        auto it = adj.find(u);
        if (it == adj.end()) continue;

        for (const auto& edge : it->second) {
            string v = edge.target_dest;

            if (bfs) {
                if (!parent.count(v) && v != start) {
                    parent[v] = u;
                    q.push(v);
                }
            } else {
                double d = dist[u] + edge.distance;

                if (!dist.count(v) || d < dist[v]) {
                    dist[v] = d;
                    parent[v] = u;
                    pq.push({d, v});
                }
            }
        }
    }

    if (bfs) {
        if (end != start && !parent.count(end)) return {{}, -1};
    } else if (!dist.count(end)) {
        return {{}, -1};
    }

    vector<string> path;
    string current = end;

    while (current != start) {
        path.push_back(current);
        if (!parent.count(current)) return {{}, -1};
        current = parent[current];
    }

    path.push_back(start);
    reverse(path.begin(), path.end());

    return {path, bfs ? -1 : dist[end]};
}

// Constructor
RouteManager::RouteManager() {
    loadLocationsFromCSV("data_stored/locations.csv");
    roadNetworkLoaded = loadRoadNetworkCSV("data_stored/roads_network.csv");

    if (!roadNetworkLoaded)
        cerr << "Road network could not be loaded." << endl;
}

// Load locations
bool RouteManager::loadLocationsFromCSV(const string& filename) {
    ifstream file(filename);

    if (!file.is_open()) {
        file.clear();
        file.open("../" + filename);
    }

    if (!file.is_open()) return false;

    locations.clear();
    string line;
    getline(file, line);

    while (getline(file, line)) {
        stringstream ss(line);
        string name, type, city, lat, lon;

        if (getline(ss, name, ',') &&
            getline(ss, type, ',') &&
            getline(ss, city, ',') &&
            getline(ss, lat, ',') &&
            getline(ss, lon)) {

            try {
                locations.push_back(
                    LocationRecord(name, type, city, stod(lat), stod(lon))
                );
                addNewLocation(name);
            } catch (...) {}
        }
    }

    cout << "Loaded " << locations.size() << " locations." << endl;
    return true;
}

// Read road geometry
static vector<pair<double, double>> parseRoadGeometry(const string& raw) {
    vector<pair<double, double>> points;
    stringstream ss(raw);
    string token;

    while (getline(ss, token, ';')) {
        size_t pos = token.find(':');

        if (pos != string::npos) {
            try {
                points.push_back({
                    stod(token.substr(0, pos)),
                    stod(token.substr(pos + 1))
                });
            } catch (...) {}
        }
    }

    return points;
}

// Load road network
bool RouteManager::loadRoadNetworkCSV(const string& filename) {
    ifstream file(filename);

    if (!file.is_open()) {
        file.clear();
        file.open("../" + filename);
    }

    if (!file.is_open()) {
        file.clear();
        file.open("data/" + filename);
    }

    if (!file.is_open()) return false;

    roadAdjacency.clear();
    roadNodeCoordinates.clear();

    string line;
    getline(file, line);
    int count = 0;

    while (getline(file, line)) {
        stringstream ss(line);
        string from, to, distanceText, oneway, geometryText;

        if (!getline(ss, from, ',') ||
            !getline(ss, to, ',') ||
            !getline(ss, distanceText, ',') ||
            !getline(ss, oneway, ',') ||
            !getline(ss, geometryText)) continue;

        try {
            double distance = stod(distanceText);
            auto geometry = parseRoadGeometry(geometryText);

            if (from.empty() || to.empty() ||
                distance <= 0 || geometry.size() < 2) continue;

            roadNodeCoordinates[from] = geometry.front();
            roadNodeCoordinates[to] = geometry.back();

            roadAdjacency[from].push_back({to, distance, geometry});

            // Reverse connection, as in the original implementation
            reverse(geometry.begin(), geometry.end());
            roadAdjacency[to].push_back({from, distance, geometry});

            count++;
        } catch (...) {}
    }

    cout << "Loaded " << count << " road segments." << endl;
    return count > 0;
}

// Find nearest road node
pair<string, double> RouteManager::findNearestRoadNode(
    double lat, double lon) const {

    string nearest;
    double minDist = INF;

    for (const auto& item : roadNodeCoordinates) {
        if (roadAdjacency.find(item.first) == roadAdjacency.end())
            continue;

        double d = haversineKm(lat, lon,
            item.second.first, item.second.second);

        if (d < minDist) {
            minDist = d;
            nearest = item.first;
        }
    }

    return {nearest, minDist};
}

// Common road routing using BFS or Dijkstra
static RoadRouteResult buildRoadRouteResult(
    const string& start, const string& end,
    double startLat, double startLon,
    double endLat, double endLon,
    const unordered_map<string, pair<double, double>>& coords,
    const unordered_map<string, vector<RouteManager::RoadEdge>>& adj,
    bool bfs) {

    RoadRouteResult result;
    if (start.empty() || end.empty()) return result;

    unordered_map<string, string> parent;
    unordered_map<string, double> dist;
    unordered_map<string, vector<pair<double, double>>> geometry;
    unordered_map<string, double> edgeDist;

    queue<string> q;
    priority_queue<pair<double, string>,
        vector<pair<double, string>>,
        greater<pair<double, string>>> pq;

    if (bfs) q.push(start);
    else {
        dist[start] = 0;
        pq.push({0, start});
    }

    while (bfs ? !q.empty() : !pq.empty()) {
        string u;

        if (bfs) {
            u = q.front();
            q.pop();
        } else {
            auto current = pq.top();
            pq.pop();
            u = current.second;

            if (current.first > dist[u]) continue;
        }

        if (u == end) break;

        auto it = adj.find(u);
        if (it == adj.end()) continue;

        for (const auto& edge : it->second) {
            string v = edge.target;

            if (bfs) {
                if (!parent.count(v) && v != start) {
                    parent[v] = u;
                    geometry[v] = edge.geometry;
                    edgeDist[v] = edge.distanceKm;
                    q.push(v);
                }
            } else {
                double d = dist[u] + edge.distanceKm;

                if (!dist.count(v) || d < dist[v]) {
                    dist[v] = d;
                    parent[v] = u;
                    geometry[v] = edge.geometry;
                    edgeDist[v] = edge.distanceKm;
                    pq.push({d, v});
                }
            }
        }
    }

    if (start != end && !parent.count(end)) return result;

    vector<string> path;
    string current = end;
    path.push_back(current);

    while (current != start) {
        if (!parent.count(current)) return RoadRouteResult();
        current = parent[current];
        path.push_back(current);
    }

    reverse(path.begin(), path.end());
    result.path = path;
    result.hops = (int)path.size() - 1;

    if (!coords.count(start) || !coords.count(end))
        return RoadRouteResult();

    result.coordinates.push_back({startLat, startLon});

    auto startPoint = coords.at(start);
    auto endPoint = coords.at(end);

    if (haversineKm(startLat, startLon,
        startPoint.first, startPoint.second) > 0.001)
        result.coordinates.push_back(startPoint);

    for (int i = 1; i < (int)path.size(); i++) {
        string node = path[i];

        for (const auto& point : geometry[node]) {
            if (result.coordinates.empty() ||
                haversineKm(
                    result.coordinates.back().first,
                    result.coordinates.back().second,
                    point.first, point.second) > 0.00001) {
                result.coordinates.push_back(point);
            }
        }

        result.distanceKm += edgeDist[node];
    }

    if (haversineKm(
        result.coordinates.back().first,
        result.coordinates.back().second,
        endLat, endLon) > 0.001)
        result.coordinates.push_back({endLat, endLon});

    result.distanceKm += haversineKm(
        startLat, startLon, startPoint.first, startPoint.second);

    result.distanceKm += haversineKm(
        endLat, endLon, endPoint.first, endPoint.second);

    result.success = result.coordinates.size() >= 2;
    return result;
}

// Road Dijkstra
RoadRouteResult RouteManager::getRoadDijkstraRoute(
    double startLat, double startLon,
    double endLat, double endLon) const {

    if (!roadNetworkLoaded) return {};

    auto start = findNearestRoadNode(startLat, startLon);
    auto end = findNearestRoadNode(endLat, endLon);

    if (start.second > 35 || end.second > 35) return {};

    return buildRoadRouteResult(
        start.first, end.first, startLat, startLon,
        endLat, endLon, roadNodeCoordinates, roadAdjacency, false);
}

// Road BFS
RoadRouteResult RouteManager::getRoadBFSRoute(
    double startLat, double startLon,
    double endLat, double endLon) const {

    if (!roadNetworkLoaded) return {};

    auto start = findNearestRoadNode(startLat, startLon);
    auto end = findNearestRoadNode(endLat, endLon);

    if (start.second > 35 || end.second > 35) return {};

    return buildRoadRouteResult(
        start.first, end.first, startLat, startLon,
        endLat, endLon, roadNodeCoordinates, roadAdjacency, true);
}

bool RouteManager::isRoadNetworkLoaded() const {
    return roadNetworkLoaded;
}

const vector<LocationRecord>& RouteManager::getAllLocations() const {
    return locations;
}

// Expand common abbreviations
static string expandAbbreviations(const string& query) {
    string s = toLowerStr(query);

    for (char& c : s)
        if (c == ',' || c == '.' || c == '-' || c == '/') c = ' ';

    stringstream ss(s);
    string word, result;

    while (ss >> word) {
        if (word == "sec") word = "sector";
        else if (word == "stn") word = "station";
        else if (word == "cp") word = "connaught place";
        else if (word == "ndls") word = "new delhi railway";
        else if (word == "nzm") word = "hazrat nizamuddin";
        else if (word == "anvt") word = "anand vihar";
        else if (word == "gzb") word = "ghaziabad";
        else if (word == "ggn") word = "gurugram";
        else if (word == "fbd") word = "faridabad";

        if (!result.empty()) result += " ";
        result += word;
    }

    return result;
}

// Search locations
vector<LocationRecord> RouteManager::searchLocations(
    const string& query, int maxResults) const {

    vector<pair<int, LocationRecord>> scored;

    string q = toLowerStr(query);
    string expanded = expandAbbreviations(query);

    for (const auto& loc : locations) {
        string name = toLowerStr(loc.name);
        string city = toLowerStr(loc.city);
        string type = toLowerStr(loc.type);

        int score = 0;

        if (name == q || name == expanded) score = 120;
        else if (name.find(q) == 0 || name.find(expanded) == 0) score = 100;
        else if (name.find(q) != string::npos ||
                 name.find(expanded) != string::npos) score = 80;
        else if (city.find(q) != string::npos ||
                 city.find(expanded) != string::npos) score = 60;
        else if (type.find(q) != string::npos ||
                 type.find(expanded) != string::npos) score = 50;

        if (score) scored.push_back({score, loc});
    }

    sort(scored.begin(), scored.end(),
        [](const auto& a, const auto& b) {
            return a.first > b.first;
        });

    vector<LocationRecord> results;

    for (int i = 0; i < (int)scored.size() && i < maxResults; i++)
        results.push_back(scored[i].second);

    return results;
}

// Find nearest location
LocationRecord RouteManager::findNearestLocation(
    double lat, double lon) const {

    LocationRecord best;
    double minDist = INF;

    for (const auto& loc : locations) {
        double d = haversineKm(lat, lon, loc.lat, loc.lon);

        if (d < minDist) {
            minDist = d;
            best = loc;
        }
    }

    return best;
}

// Find location by name
bool RouteManager::findLocationByName(
    const string& name, LocationRecord& outLoc) const {

    string target = toLowerStr(name);

    for (const auto& loc : locations) {
        string current = toLowerStr(loc.name);

        if (current == target || current.find(target) != string::npos) {
            outLoc = loc;
            return true;
        }
    }

    return false;
}

// Get coordinates for a path
vector<pair<double, double>> RouteManager::getPathCoordinates(
    const vector<string>& path) const {

    vector<pair<double, double>> coords;

    for (const auto& name : path) {
        LocationRecord loc;

        if (findLocationByName(name, loc))
            coords.push_back({loc.lat, loc.lon});
    }

    return coords;
}

void RouteManager::addNewLocation(const string& location) {
    mapGraph.addLocation(location);
}

void RouteManager::addNewRoute(
    const string& u, const string& v, double distance) {
    mapGraph.addRoute(u, v, distance);
}

void RouteManager::showNetwork() const {
    mapGraph.displayNetwork();
}

// Normal graph Dijkstra
pair<vector<string>, double> RouteManager::getShortestPath(
    const string& startIn, const string& endIn) const {

    string start = startIn, end = endIn;
    LocationRecord loc;

    if (!mapGraph.locationExists(start) &&
        findLocationByName(start, loc) &&
        mapGraph.locationExists(loc.name))
        start = loc.name;

    if (!mapGraph.locationExists(end) &&
        findLocationByName(end, loc) &&
        mapGraph.locationExists(loc.name))
        end = loc.name;

    if (!mapGraph.locationExists(start) ||
        !mapGraph.locationExists(end))
        return {{}, -1};

    auto result = graphPath(mapGraph.getlist(), start, end, false);

    if (result.second >= 0)
        result.second = round(result.second * 100) / 100.0;

    return result;
}


vector<string> RouteManager::getBFSPath(
    const string& startIn, const string& endIn) const {

    string start = startIn, end = endIn;
    LocationRecord loc;

    if (!mapGraph.locationExists(start) &&
        findLocationByName(start, loc) &&
        mapGraph.locationExists(loc.name))
        start = loc.name;

    if (!mapGraph.locationExists(end) &&
        findLocationByName(end, loc) &&
        mapGraph.locationExists(loc.name))
        end = loc.name;

    if (!mapGraph.locationExists(start) ||
        !mapGraph.locationExists(end))
        return {};

    return graphPath(mapGraph.getlist(), start, end, true).first;
}
