#include <iostream>
#include <vector>
#include <mutex>
#include <thread>
#include <asio.hpp>

#include <FL/Fl.H>
#include <FL/Fl_Window.H>
#include <FL/fl_draw.H>
#include <FL/Fl_Box.H>

#include "f1_telemetry.h"  // Your telemetry structs

// -----------------------------
// Config
// -----------------------------
const char* LISTENING_IP = "192.168.1.8";
const int LISTENING_PORT = 20777;

// -----------------------------
// Shared data between ASIO + FLTK
// -----------------------------
std::vector<std::pair<float, float>> raceLine;  // (X, Z)
std::mutex raceLineMutex;
std::atomic<bool> raceStarted = false;

// -----------------------------
// GUI Widget
// -----------------------------
class RaceLineWidget : public Fl_Box {
public:
    RaceLineWidget(int X, int Y, int W, int H) : Fl_Box(X, Y, W, H) {}

    void draw() override {

        if (!raceStarted) {
            return;
        }

        Fl_Box::draw();
    
        std::lock_guard<std::mutex> lock(raceLineMutex);
    
        if (raceLine.size() < 2) {
            return;
        }
    
        fl_color(FL_RED);
        fl_line_style(FL_SOLID, 2);
    
        float scale = 0.5f;   // Adjust manually if needed
        float offsetX = w() / 2.0f;
        float offsetY = h() / 2.0f;
    
    
        for (size_t i = 0; i < raceLine.size() - 1; i++) {
            // Original world coords
            float wx1 = raceLine[i].first;
            float wz1 = raceLine[i].second;
            float wx2 = raceLine[i + 1].first;
            float wz2 = raceLine[i + 1].second;
    
            // Map world -> screen
            int x1 = static_cast<int>(wx1 * scale + offsetX);
            int y1 = static_cast<int>(-wz1 * scale + offsetY); // flip Z
            int x2 = static_cast<int>(wx2 * scale + offsetX);
            int y2 = static_cast<int>(-wz2 * scale + offsetY);
    
            // Draw line
            fl_line(x1, y1, x2, y2);
        }
    
        fl_line_style(0); // reset line style
    }
    
};

// -----------------------------
// UDP Listener
// -----------------------------
void listenForPackets() {
    try {
        asio::io_context io_context;

        asio::ip::udp::endpoint listen_endpoint(
            asio::ip::address::from_string(LISTENING_IP),
            LISTENING_PORT
        );

        asio::ip::udp::socket socket(io_context, listen_endpoint);

        std::cout << "Listening for packets on " << LISTENING_IP << ":" << LISTENING_PORT << std::endl;
        std::cout << "Press Ctrl+C to exit" << std::endl;
        while (true) {
            std::vector<char> buffer(2048);
            asio::ip::udp::endpoint sender_endpoint;

            size_t bytes_received = socket.receive_from(
                asio::buffer(buffer),
                sender_endpoint
            );

            if (bytes_received < sizeof(PacketHeader)) continue;

            const PacketHeader* header = reinterpret_cast<const PacketHeader*>(buffer.data());

            // Motion packet is ID = 0
            int packetId = static_cast<int>(header->m_packetID);
            switch (packetId) {
                case 0: {
                    if (!raceStarted) {
                        break;
                    }
                    const PacketMotionData* motion =
                    reinterpret_cast<const PacketMotionData*>(buffer.data());

                    int playerIdx = static_cast<int>(header->m_playerCarIndex);
                    const CarMotionData& car = motion->m_carMotionData[playerIdx];

                    {
                        std::lock_guard<std::mutex> lock(raceLineMutex);
                        raceLine.emplace_back(car.m_worldPositionX, car.m_worldPositionZ);
                        if (raceLine.size() > 5000) {
                            raceLine.erase(raceLine.begin());
                        }
                    }
                    break;
                }
                case 2: {
                    if (raceStarted) {
                        break;
                    }
                    const PacketLapData* lap = 
                        reinterpret_cast<const PacketLapData*>(buffer.data());
                    
                    int playerIdx = static_cast<int>(header->m_playerCarIndex);
                    const LapData& car = lap->m_lapData[playerIdx];
                    int currentLapTimeInMS = static_cast<int>(car.m_currentLapTimeInMS);
                    
                    if (!raceStarted && currentLapTimeInMS != 0) {
                        {
                            std::lock_guard<std::mutex> lock(raceLineMutex);
                            raceLine.clear(); // Clear old points
                        }
                        raceStarted = true;
                        std::cout << "[DEBUG] starting lap received → start drawing race line\n";
                    }
                    break;
                }
                case 3: {
                    const PacketEventData* event =
                    reinterpret_cast<const PacketEventData*>(buffer.data());

                    std::string ev(event->m_eventStringCode,
                        event->m_eventStringCode + 4); // 4-char code
     
                    // do something with event data
                    break;
                }
                default:
                    break;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Error in listener: " << e.what() << std::endl;
    }
}


void refresh_cb(void* v) {
    auto* w = static_cast<Fl_Widget*>(v);
    w->redraw();
    Fl::repeat_timeout(0.05, refresh_cb, v);
}

// -----------------------------
// Main
// -----------------------------
int main() {
    // Start telemetry listener thread
    std::thread listenerThread(listenForPackets);

    // Start FLTK GUI
    Fl_Window win(800, 600, "F1 22 Race Line");
    RaceLineWidget rl(0, 0, 800, 600);
    win.end();
    win.show();

    // Timer to refresh GUI
    Fl::add_timeout(0.05, refresh_cb, &rl);

    Fl::run();

    listenerThread.join();
    return 0;
}
