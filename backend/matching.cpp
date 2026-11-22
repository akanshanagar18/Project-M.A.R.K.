
#ifndef MATCHING_H
#define MATCHING_H

#include <iostream>
#include <vector>
#include <queue>
#include <cmath>
#include <string>
#include <algorithm>
#include <cctype>
#include "users_management.cpp"

using namespace std;

const int MAX_TIME_DIFFERENCE = 45;
const int FARE_PER_STOP = 10;
const int SHARED_CAB_FARE = 80;

class match_class {
public:
    User candidate;
    int sharedSegments = 0;
    int score = 0;
    int timeDifference = 0;
    int estimatedFare = 0;
    string matchType = "";
};

struct compare {
    bool operator()(const match_class& a, const match_class& b) {
        if (a.score != b.score)
            return a.score < b.score;
        return a.timeDifference > b.timeDifference;
    }
};

typedef priority_queue<match_class, vector<match_class>, compare> MatchQueue;

inline string cleanLocationName(const string& str) {
    string s = toLower(str);
    string words[] = {"metro", "station", "stn", "noida", "delhi", ",", ".", "-", "(", ")"};

    for (string w : words) {
        size_t pos = 0;
        while ((pos = s.find(w, pos)) != string::npos)
            s.replace(pos, w.length(), " ");
    }

    string result = "";

    for (char c : s) {
        if (isalnum(c))
            result += c;
        else if (!result.empty() && result.back() != ' ')
            result += ' ';
    }

    if (!result.empty() && result.back() == ' ')
        result.pop_back();

    return result;
}

inline bool same(const string& a, const string& b) {
    string x = toLower(a);
    string y = toLower(b);

    if (x == y)
        return true;

    if (x.empty() || y.empty())
        return false;

    if (x.find(y) != string::npos || y.find(x) != string::npos)
        return true;

    x = cleanLocationName(a);
    y = cleanLocationName(b);

    return !x.empty() && !y.empty() &&
           (x == y || x.find(y) != string::npos || y.find(x) != string::npos);
}

inline int findStation(const string& name) {
    string s = toLower(name);

    for (int i = 0; i < TOTAL_STATIONS; i++) {
        string station = toLower(stations[i]);

        if (s == station || s.find(station) != string::npos ||
            station.find(s) != string::npos || same(name, stations[i]))
            return i;
    }

    return -1;
}

inline int parseTimeToMinutes(const string& t) {
    string s = toLower(t);
    bool pm = s.find("pm") != string::npos;
    bool am = s.find("am") != string::npos;

    string clean = "";

    for (char c : t) {
        if (isdigit(c) || c == ':')
            clean += c;
    }

    if (clean.empty())
        return 540;

    int h = 9, m = 0;
    size_t pos = clean.find(':');

    try {
        if (pos != string::npos) {
            h = stoi(clean.substr(0, pos));
            if (pos + 1 < clean.length())
                m = stoi(clean.substr(pos + 1));
        } else {
            int val = stoi(clean);
            h = val >= 100 ? val / 100 : val;
            m = val >= 100 ? val % 100 : 0;
        }
    } catch (...) {
        return 540;
    }

    if (pm && h < 12)
        h += 12;

    if (am && h == 12)
        h = 0;

    return (h * 60 + m) % 1440;
}

inline int timeDifference(const string& a, const string& b) {
    int diff = abs(parseTimeToMinutes(a) - parseTimeToMinutes(b));
    return min(diff, 1440 - diff);
}

inline bool isMetroTrain(const string& mode) {
    string s = toLower(mode);

    return s.find("metro") != string::npos ||
           s.find("train") != string::npos;
}

inline bool evaluateMatch(const User& u, const User& c, match_class& m) {
    int score = 0, shared = 0;
    string type = "";

    bool sameSrc = same(u.source, c.source);
    bool sameDst = same(u.destination, c.destination);

    bool uCab = toLower(u.transportMode).find("cab") != string::npos ||
                toLower(u.transportMode).find("auto") != string::npos ||
                toLower(u.transportMode).find("van") != string::npos ||
                toLower(u.transportMode).find("carpool") != string::npos ||
                toLower(u.transportMode).find("taxi") != string::npos;

    bool cCab = toLower(c.transportMode).find("cab") != string::npos ||
                toLower(c.transportMode).find("auto") != string::npos ||
                toLower(c.transportMode).find("van") != string::npos ||
                toLower(c.transportMode).find("carpool") != string::npos ||
                toLower(c.transportMode).find("taxi") != string::npos;

    bool uMetro = isMetroTrain(u.transportMode);
    bool cMetro = isMetroTrain(c.transportMode);

    bool sameMode = toLower(u.transportMode) == toLower(c.transportMode) ||
                    (uCab && cCab) || (uMetro && cMetro);

    if (sameMode) {
        if (uMetro || cMetro) {
            int s1 = findStation(u.source);
            int d1 = findStation(u.destination);
            int s2 = findStation(c.source);
            int d2 = findStation(c.destination);

            if (s1 >= 0 && d1 >= 0 && s2 >= 0 && d2 >= 0) {
                bool dir1 = d1 >= s1;
                bool dir2 = d2 >= s2;

                if (dir1 == dir2) {
                    int first = max(min(s1, d1), min(s2, d2));
                    int last = min(max(s1, d1), max(s2, d2));
                    shared = max(0, last - first);

                    if (shared > 0) {
                        if (sameSrc && sameDst) {
                            score = 100;
                            type = "Same Metro/Train Route";
                        } else if (shared >= abs(s1 - d1) ||
                                   shared >= abs(s2 - d2)) {
                            score = 90;
                            type = "Full Route Overlap (" + to_string(shared) + " stations)";
                        } else {
                            score = 75;
                            type = "Partial Route Overlap (" + to_string(shared) + " stations)";
                        }
                    }
                }
            } else if (sameSrc && sameDst) {
                score = 100;
                shared = 1;
                type = "Same Boarding and Destination";
            } else if (sameSrc || sameDst) {
                score = 75;
                shared = 1;
                type = "Common Station";
            }
        } else {
            string mode = toLower(u.transportMode);
            bool allowed = mode != "bike" && mode != "walking";

            if (sameSrc && sameDst) {
                score = 100;
                shared = 1;
                type = "Exact Direct Route Match";
            } else if (allowed && sameSrc) {
                score = 85;
                shared = 1;
                type = "Common Pickup Location";
            } else if (allowed && sameDst) {
                score = 85;
                shared = 1;
                type = "Common Drop-off Destination";
            }
        }
    }

    if (score == 0 && u.wantsSharedCab && c.wantsSharedCab) {
        if (!u.boardingStation.empty() &&
            same(u.boardingStation, c.boardingStation)) {
            score = 65;
            shared = 1;
            type = "Shared Cab to Transit Hub";
        } else if (sameDst) {
            score = 55;
            shared = 1;
            type = "Shared Cab to Common Destination";
        } else if (sameSrc) {
            score = 50;
            shared = 1;
            type = "Shared Cab from Common Origin";
        }
    }

    if (score == 0)
        return false;

    int fare = (uCab || cCab || score == 65 || score == 55 || score == 50)
               ? SHARED_CAB_FARE
               : FARE_PER_STOP * max(shared, 1);

    if (fare > u.budget || fare > c.budget)
        return false;

    m.candidate = c;
    m.sharedSegments = shared;
    m.score = score;
    m.estimatedFare = fare;
    m.matchType = type;

    return true;
}

inline MatchQueue matchRides(const User& user, const vector<User>& candidates) {
    MatchQueue pq;

    for (const auto& c : candidates) {
        if (c.id == user.id || !c.hasRequest)
            continue;

        if ((c.isMatched || user.isMatched) &&
            (!user.allowMultiple || !c.allowMultiple))
            continue;

        int diff = timeDifference(user.preferredTime, c.preferredTime);

        if (diff > MAX_TIME_DIFFERENCE)
            continue;

        bool uSame = toLower(user.genderPreference) == "same" ||
                     toLower(user.genderPreference) == "same gender only";

        bool cSame = toLower(c.genderPreference) == "same" ||
                     toLower(c.genderPreference) == "same gender only";

        if ((uSame || cSame) && !same(user.gender, c.gender))
            continue;

        match_class result;

        if (evaluateMatch(user, c, result)) {
            result.timeDifference = diff;
            pq.push(result);
        }
    }

    return pq;
}

inline void displayResults(MatchQueue pq) {
    if (pq.empty()) {
        cout << "\nNo compatible rides found.\n";
        return;
    }

    cout << "\n========== MATCH RESULTS ==========\n";

    int rank = 1;

    while (!pq.empty()) {
        match_class m = pq.top();
        pq.pop();

        cout << "\nMatch Rank      : " << rank++;
        cout << "\nCandidate       : " << m.candidate.name
             << " (ID #" << m.candidate.id << ")";
        cout << "\nTransport       : " << m.candidate.transportMode;
        cout << "\nRoute           : " << m.candidate.source
             << " -> " << m.candidate.destination;
        cout << "\nMatch Type      : " << m.matchType;
        cout << "\nCompatibility   : " << m.score << " / 100";
        cout << "\nTime Difference : " << m.timeDifference << " minutes";
        cout << "\nEstimated Fare  : Rs. " << m.estimatedFare;
        cout << "\n-----------------------------------\n";
    }
}

inline void findMatchesCLI(UserManager& manager) {
    int id;

    cout << "\nEnter your User ID: ";
    cin >> id;

    User user;

    if (!manager.getUserById(id, user)) {
        cout << "\nUser not found! Register first.\n";
        return;
    }

    if (!user.hasRequest) {
        cout << "\nYou have no active ride request. Request a ride first.\n";
        return;
    }

    MatchQueue pq = matchRides(user, manager.getAllUsers());
    displayResults(pq);
}

#ifndef NO_STANDALONE_MAIN
int main() {
    UserManager manager;
    int choice;

    do {
        cout << "\n1. Register User\n2. Request Ride\n3. Find Matches\n0. Exit\nEnter: ";
        cin >> choice;

        if (choice == 1)
            manager.registerUser();
        else if (choice == 2)
            manager.requestRide();
        else if (choice == 3)
            findMatchesCLI(manager);

    } while (choice != 0);

    return 0;
}
#endif

#endif
