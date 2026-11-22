
#include "../header_files/ride_manager.h"
#include <iostream>

using namespace std;

void Ride_Manager::add_ride_req(int user_id, string initial_dest,
    string final_dest, int time, string mode, double budget) {

    riderequest req;

    req.id = next_request_id++;
    req.user_id = user_id;
    req.initial_destination = initial_dest;
    req.final_destination = final_dest;
    req.time = time;
    req.mode = mode;
    req.budget = budget;

    pending_queue.push(req);

    RideAction action;
    action.type = BOOK;
    action.req = req;
    undo_stack.push(action);

    cout << "Ride request added successfully. ID: " << req.id << endl;
}


void Ride_Manager::process_nextride(double fare) {
    if (pending_queue.empty()) {
        cout << "No pending ride requests." << endl;
        return;
    }

    riderequest req = pending_queue.front();
    pending_queue.pop();

    Complete_Ride record;
    record.id = next_ride_id++;
    record.user_ids.push_back(req.user_id);
    record.initial_destination = req.initial_destination;
    record.final_destination = req.final_destination;
    record.mode = req.mode;
    record.fare = fare;

    ride_history.push_back(record);

    RideAction action;
    action.type = COMPLETE;
    action.rec = record;
    undo_stack.push(action);

    cout << "Ride processed successfully. ID: " << record.id << endl;
}


bool Ride_Manager::undo(RideAction* undoneAction) {
    if (undo_stack.empty()) return false;

    RideAction action = undo_stack.top();
    undo_stack.pop();

    if (undoneAction != nullptr)
        *undoneAction = action;

    if (action.type == BOOK) {
        return cancel_request(action.req.id);
    }

    if (action.type == COMPLETE) {
        for (auto it = ride_history.begin(); it != ride_history.end(); it++) {
            if (it->id == action.rec.id) {
                ride_history.erase(it);
                cout << "Completed ride cancelled." << endl;
                return true;
            }
        }
    }

    return false;
}


void Ride_Manager::displaypending_queue() const {
    if (pending_queue.empty()) {
        cout << "No pending ride requests." << endl;
        return;
    }

    queue<riderequest> temp = pending_queue;

    while (!temp.empty()) {
        riderequest r = temp.front();
        temp.pop();

        cout << "ID: " << r.id
             << " | User: " << r.user_id
             << " | From: " << r.initial_destination
             << " | To: " << r.final_destination
             << " | Mode: " << r.mode
             << " | Budget: Rs. " << r.budget << endl;
    }
}

void Ride_Manager::display_ride_history() const {
    if (ride_history.empty()) {
        cout << "No completed rides yet." << endl;
        return;
    }

    for (const auto& r : ride_history) {
        cout << "Ride ID: " << r.id
             << " | User: " << (r.user_ids.empty() ? -1 : r.user_ids[0])
             << " | From: " << r.initial_destination
             << " | To: " << r.final_destination
             << " | Mode: " << r.mode
             << " | Fare: Rs. " << r.fare << endl;
    }
}


void Ride_Manager::displaystats() const {
    cout << "\nRIDE STATISTICS\n";
    cout << "Total Completed Rides: " << ride_history.size() << endl;
    cout << "Total Revenue: Rs. " << get_total_revenue() << endl;
}


vector<riderequest> Ride_Manager::all_pending_requests() const {
    vector<riderequest> result;
    queue<riderequest> temp = pending_queue;

    while (!temp.empty()) {
        result.push_back(temp.front());
        temp.pop();
    }

    return result;
}


double Ride_Manager::get_total_revenue() const {
    double total = 0;

    for (const auto& r : ride_history)
        total += r.fare;

    return total;
}


bool Ride_Manager::cancel_request(int req_id) {
    queue<riderequest> temp;
    bool found = false;

    while (!pending_queue.empty()) {
        riderequest r = pending_queue.front();
        pending_queue.pop();

        if (r.id == req_id)
            found = true;
        else
            temp.push(r);
    }

    pending_queue = temp;
    return found;
}

void Ride_Manager::clear_all() {
    pending_queue = queue<riderequest>();
    undo_stack = stack<RideAction>();
    ride_history.clear();
}

void Ride_Manager::load_pending_request(const riderequest& req) {
    if (req.id >= next_request_id)
        next_request_id = req.id + 1;

    pending_queue.push(req);
}

void Ride_Manager::load_history_record(const Complete_Ride& rec) {
    if (rec.id >= next_ride_id)
        next_ride_id = rec.id + 1;

    ride_history.push_back(rec);
}
