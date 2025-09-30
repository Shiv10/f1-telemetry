#include <iostream>
#include <vector>
#include <mutex>
#include <thread>
#include <asio.hpp>

#include <FL/Fl.H>
#include <FL/Fl_Window.H>
#include <FL/fl_draw.H>
#include <FL/Fl_Box.H>
#include <FL/Fl.H>
#include <FL/x.H>
#include <cmath>
#include <sstream>
#include <iomanip>

#include "f1_telemetry.h"  // Your telemetry structs

// -----------------------------
// Config
// -----------------------------
const char* LISTENING_IP = "192.168.1.5";
const int LISTENING_PORT = 20777;

// -----------------------------
// Shared data between ASIO + FLTK
// -----------------------------
std::vector<std::pair<float, float>> raceLine;  // (X, Z)
std::mutex raceLineMutex;
std::atomic<bool> raceStarted = false;

// Telemetry data for display
struct TelemetryData {
    float speed = 0.0f;
    float throttle = 0.0f;
    float brake = 0.0f;
    float steer = 0.0f;
    int gear = 0;
    int rpm = 0;
    float engineTemp = 0.0f;
    int currentLap = 0;
    float lastLapTime = 0.0f;
    float currentLapTime = 0.0f;
    int position = 0;
} telemetryData;
std::mutex telemetryMutex;

// -----------------------------
// GUI Widget
// -----------------------------
// Left telemetry panel
class LeftTelemetryPanel : public Fl_Box {
public:
    LeftTelemetryPanel(int X, int Y, int W, int H) : Fl_Box(X, Y, W, H) {}

    void draw() override {
        // Black background
        fl_color(FL_BLACK);
        fl_rectf(x(), y(), w(), h());
        
        // Draw border
        fl_color(fl_rgb_color(50, 50, 50));
        fl_rect(x(), y(), w(), h());
        
        std::lock_guard<std::mutex> lock(telemetryMutex);
        
        // Title
        fl_color(fl_rgb_color(0, 255, 255));
        fl_font(FL_HELVETICA_BOLD, 20);
        fl_draw("VEHICLE DATA", x() + 20, y() + 40);
        
        int yPos = y() + 80;
        int lineHeight = 40;
        
        // Speed
        fl_color(FL_WHITE);
        fl_font(FL_HELVETICA, 14);
        fl_draw("Speed", x() + 20, yPos);
        fl_color(fl_rgb_color(0, 255, 0));
        fl_font(FL_HELVETICA_BOLD, 24);
        std::ostringstream speedStr;
        speedStr << std::fixed << std::setprecision(0) << telemetryData.speed << " km/h";
        fl_draw(speedStr.str().c_str(), x() + 20, yPos + 30);
        
        yPos += 80;
        
        // Throttle
        fl_color(FL_WHITE);
        fl_font(FL_HELVETICA, 14);
        fl_draw("Throttle", x() + 20, yPos);
        drawBar(x() + 20, yPos + 10, w() - 40, 20, telemetryData.throttle, fl_rgb_color(0, 255, 0));
        
        yPos += 50;
        
        // Brake
        fl_color(FL_WHITE);
        fl_font(FL_HELVETICA, 14);
        fl_draw("Brake", x() + 20, yPos);
        drawBar(x() + 20, yPos + 10, w() - 40, 20, telemetryData.brake, fl_rgb_color(255, 0, 0));
        
        yPos += 50;
        
        // Steering
        fl_color(FL_WHITE);
        fl_font(FL_HELVETICA, 14);
        fl_draw("Steering", x() + 20, yPos);
        drawSteeringBar(x() + 20, yPos + 10, w() - 40, 20, telemetryData.steer);
        
        yPos += 70;
        
        // Gear and RPM
        fl_color(FL_WHITE);
        fl_font(FL_HELVETICA, 14);
        fl_draw("Gear", x() + 20, yPos);
        fl_color(fl_rgb_color(255, 200, 0));
        fl_font(FL_HELVETICA_BOLD, 32);
        std::ostringstream gearStr;
        gearStr << (telemetryData.gear == 0 ? "N" : std::to_string(telemetryData.gear));
        fl_draw(gearStr.str().c_str(), x() + 20, yPos + 40);
        
        fl_color(FL_WHITE);
        fl_font(FL_HELVETICA, 14);
        fl_draw("RPM", x() + w()/2, yPos);
        fl_color(fl_rgb_color(255, 100, 100));
        fl_font(FL_HELVETICA_BOLD, 24);
        std::ostringstream rpmStr;
        rpmStr << telemetryData.rpm;
        fl_draw(rpmStr.str().c_str(), x() + w()/2, yPos + 35);
    }
    
private:
    void drawBar(int x, int y, int w, int h, float value, Fl_Color color) {
        // Background
        fl_color(fl_rgb_color(30, 30, 30));
        fl_rectf(x, y, w, h);
        
        // Border
        fl_color(fl_rgb_color(80, 80, 80));
        fl_rect(x, y, w, h);
        
        // Fill
        if (value > 0.0f) {
            fl_color(color);
            fl_rectf(x + 2, y + 2, static_cast<int>((w - 4) * value), h - 4);
        }
    }
    
    void drawSteeringBar(int x, int y, int w, int h, float value) {
        // Background
        fl_color(fl_rgb_color(30, 30, 30));
        fl_rectf(x, y, w, h);
        
        // Border
        fl_color(fl_rgb_color(80, 80, 80));
        fl_rect(x, y, w, h);
        
        // Center line
        fl_color(fl_rgb_color(100, 100, 100));
        fl_line(x + w/2, y, x + w/2, y + h);
        
        // Steering indicator
        int centerX = x + w/2;
        int indicatorX = centerX + static_cast<int>(value * (w/2));
        fl_color(fl_rgb_color(0, 150, 255));
        fl_rectf(indicatorX - 3, y + 2, 6, h - 4);
    }
};

// Right telemetry panel
class RightTelemetryPanel : public Fl_Box {
public:
    RightTelemetryPanel(int X, int Y, int W, int H) : Fl_Box(X, Y, W, H) {}

    void draw() override {
        // Black background
        fl_color(FL_BLACK);
        fl_rectf(x(), y(), w(), h());
        
        // Draw border
        fl_color(fl_rgb_color(50, 50, 50));
        fl_rect(x(), y(), w(), h());
        
        std::lock_guard<std::mutex> lock(telemetryMutex);
        
        // Title
        fl_color(fl_rgb_color(255, 100, 255));
        fl_font(FL_HELVETICA_BOLD, 20);
        fl_draw("LAP DATA", x() + 20, y() + 40);
        
        int yPos = y() + 80;
        int lineHeight = 40;
        
        // Position
        fl_color(FL_WHITE);
        fl_font(FL_HELVETICA, 14);
        fl_draw("Position", x() + 20, yPos);
        fl_color(fl_rgb_color(255, 215, 0));
        fl_font(FL_HELVETICA_BOLD, 32);
        std::ostringstream posStr;
        posStr << "P" << telemetryData.position;
        fl_draw(posStr.str().c_str(), x() + 20, yPos + 40);
        
        yPos += 80;
        
        // Current Lap
        fl_color(FL_WHITE);
        fl_font(FL_HELVETICA, 14);
        fl_draw("Current Lap", x() + 20, yPos);
        fl_color(fl_rgb_color(100, 200, 255));
        fl_font(FL_HELVETICA_BOLD, 24);
        std::ostringstream lapStr;
        lapStr << telemetryData.currentLap;
        fl_draw(lapStr.str().c_str(), x() + 20, yPos + 30);
        
        yPos += 70;
        
        // Current Lap Time
        fl_color(FL_WHITE);
        fl_font(FL_HELVETICA, 14);
        fl_draw("Current Lap Time", x() + 20, yPos);
        fl_color(fl_rgb_color(0, 255, 150));
        fl_font(FL_HELVETICA_BOLD, 20);
        std::ostringstream currentTimeStr;
        int minutes = static_cast<int>(telemetryData.currentLapTime / 60.0f);
        float seconds = telemetryData.currentLapTime - (minutes * 60.0f);
        currentTimeStr << std::setfill('0') << std::setw(2) << minutes << ":" 
                      << std::fixed << std::setprecision(3) << std::setfill('0') << std::setw(6) << seconds;
        fl_draw(currentTimeStr.str().c_str(), x() + 20, yPos + 30);
        
        yPos += 70;
        
        // Last Lap Time
        if (telemetryData.lastLapTime > 0.0f) {
            fl_color(FL_WHITE);
            fl_font(FL_HELVETICA, 14);
            fl_draw("Last Lap Time", x() + 20, yPos);
            fl_color(fl_rgb_color(255, 255, 100));
            fl_font(FL_HELVETICA_BOLD, 20);
            std::ostringstream lastTimeStr;
            int lastMinutes = static_cast<int>(telemetryData.lastLapTime / 60.0f);
            float lastSeconds = telemetryData.lastLapTime - (lastMinutes * 60.0f);
            lastTimeStr << std::setfill('0') << std::setw(2) << lastMinutes << ":" 
                       << std::fixed << std::setprecision(3) << std::setfill('0') << std::setw(6) << lastSeconds;
            fl_draw(lastTimeStr.str().c_str(), x() + 20, yPos + 30);
        }
        
        yPos += 70;
        
        // Engine Temperature
        fl_color(FL_WHITE);
        fl_font(FL_HELVETICA, 14);
        fl_draw("Engine Temp", x() + 20, yPos);
        fl_color(fl_rgb_color(255, 100, 0));
        fl_font(FL_HELVETICA_BOLD, 20);
        std::ostringstream tempStr;
        tempStr << std::fixed << std::setprecision(0) << telemetryData.engineTemp << "°C";
        fl_draw(tempStr.str().c_str(), x() + 20, yPos + 30);
    }
};

// Race line canvas widget
class RaceLineWidget : public Fl_Box {
public:
    RaceLineWidget(int X, int Y, int W, int H) : Fl_Box(X, Y, W, H) {}

    void draw() override {
        // Black background
        fl_color(FL_BLACK);
        fl_rectf(x(), y(), w(), h());
        
        // Draw border with accent color
        fl_color(fl_rgb_color(255, 0, 0));
        fl_line_style(FL_SOLID, 2);
        fl_rect(x(), y(), w(), h());
        fl_line_style(0);
        
        if (!raceStarted) {
            // Display waiting message
            fl_color(fl_rgb_color(150, 150, 150));
            fl_font(FL_HELVETICA_BOLD, 24);
            fl_draw("WAITING FOR RACE TO START...", x() + w()/2 - 200, y() + h()/2);
            return;
        }
    
        std::lock_guard<std::mutex> lock(raceLineMutex);
    
        if (raceLine.size() < 2) {
            return;
        }
    
        // Draw grid lines
        fl_color(fl_rgb_color(30, 30, 30));
        fl_line_style(FL_SOLID, 1);
        for (int i = 1; i < 10; i++) {
            int gridX = x() + (w() * i / 10);
            int gridY = y() + (h() * i / 10);
            fl_line(gridX, y(), gridX, y() + h());
            fl_line(x(), gridY, x() + w(), gridY);
        }
        
        // Draw center crosshair
        fl_color(fl_rgb_color(50, 50, 50));
        fl_line_style(FL_SOLID, 2);
        fl_line(x() + w()/2, y(), x() + w()/2, y() + h());
        fl_line(x(), y() + h()/2, x() + w(), y() + h()/2);
    
        // Draw race line with gradient effect
        float scale = 0.4f;
        float offsetX = x() + w() / 2.0f;
        float offsetY = y() + h() / 2.0f;
    
        for (size_t i = 0; i < raceLine.size() - 1; i++) {
            float wx1 = raceLine[i].first;
            float wz1 = raceLine[i].second;
            float wx2 = raceLine[i + 1].first;
            float wz2 = raceLine[i + 1].second;
    
            int x1 = static_cast<int>(wx1 * scale + offsetX);
            int y1 = static_cast<int>(-wz1 * scale + offsetY);
            int x2 = static_cast<int>(wx2 * scale + offsetX);
            int y2 = static_cast<int>(-wz2 * scale + offsetY);
    
            // Color gradient from red to cyan based on position
            float ratio = static_cast<float>(i) / raceLine.size();
            int r = static_cast<int>(255 * (1.0f - ratio));
            int g = static_cast<int>(100 * ratio);
            int b = static_cast<int>(255 * ratio);
            fl_color(fl_rgb_color(r, g, b));
            
            fl_line_style(FL_SOLID, 3);
            fl_line(x1, y1, x2, y2);
        }
        
        // Draw current position marker
        if (!raceLine.empty()) {
            float wx = raceLine.back().first;
            float wz = raceLine.back().second;
            int px = static_cast<int>(wx * scale + offsetX);
            int py = static_cast<int>(-wz * scale + offsetY);
            
            fl_color(fl_rgb_color(0, 255, 0));
            fl_circle(px, py, 8);
            fl_color(FL_BLACK);
            fl_circle(px, py, 4);
        }
    
        fl_line_style(0);
        
        // Draw title
        fl_color(FL_WHITE);
        fl_font(FL_HELVETICA_BOLD, 16);
        fl_draw("RACE LINE", x() + 10, y() + 20);
    }
};

void drawRaceLine(const std::vector<char>& buffer, const PacketHeader* header) {
    if (!raceStarted) {
        return;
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
}

void updateTelemetryData(const std::vector<char>& buffer, const PacketHeader* header) {
    const PacketCarTelemetryData* telemetry =
        reinterpret_cast<const PacketCarTelemetryData*>(buffer.data());
    
    int playerIdx = static_cast<int>(header->m_playerCarIndex);
    const CarTelemetryData& car = telemetry->m_carTelemetryData[playerIdx];
    
    std::lock_guard<std::mutex> lock(telemetryMutex);
    telemetryData.speed = car.m_speed;
    telemetryData.throttle = car.m_throttle / 100.0f;
    telemetryData.brake = car.m_brake / 100.0f;
    telemetryData.steer = car.m_steer / 100.0f;
    telemetryData.gear = car.m_gear;
    telemetryData.rpm = car.m_engineRPM;
    telemetryData.engineTemp = car.m_engineTemperature;
}

void updateLapData(const std::vector<char>& buffer, const PacketHeader* header) {
    const PacketLapData* lap = 
        reinterpret_cast<const PacketLapData*>(buffer.data());
    
    int playerIdx = static_cast<int>(header->m_playerCarIndex);
    const LapData& car = lap->m_lapData[playerIdx];
    
    std::lock_guard<std::mutex> lock(telemetryMutex);
    telemetryData.currentLap = car.m_currentLapNum;
    telemetryData.currentLapTime = car.m_currentLapTimeInMS / 1000.0f;
    telemetryData.lastLapTime = car.m_lastLapTimeInMS / 1000.0f;
    telemetryData.position = car.m_carPosition;
}

void startRaceIfRequired(const std::vector<char>& buffer, const PacketHeader* header) {
    if (raceStarted) {
        return;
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
}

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
                    drawRaceLine(buffer, header);
                    break;
                }
                case 2: {
                    startRaceIfRequired(buffer, header);
                    updateLapData(buffer, header);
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
                case 6: {
                    updateTelemetryData(buffer, header);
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
    auto* w = static_cast<Fl_Window*>(v);
    w->redraw();
    Fl::repeat_timeout(0.05, refresh_cb, v);
}

// -----------------------------
// Main
// -----------------------------
int main() {
    // Start telemetry listener thread
    std::thread listenerThread(listenForPackets);

    // Get screen dimensions for fullscreen
    int screenX, screenY, screenW, screenH;
    Fl::screen_xywh(screenX, screenY, screenW, screenH);
    
    // Create fullscreen window with black background
    Fl_Window win(0, 0, screenW, screenH, "F1 Telemetry Dashboard");
    win.color(FL_BLACK);
    win.fullscreen();
    
    // Calculate layout dimensions
    // Left panel: 25% width, full height
    int leftPanelW = screenW / 4;
    int leftPanelH = screenH;
    
    // Center canvas: 50% width, 50% height (centered vertically)
    int canvasW = screenW / 2;
    int canvasH = screenH / 2;
    int canvasX = leftPanelW;
    int canvasY = screenH / 4;  // Center vertically
    
    // Right panel: 25% width, full height
    int rightPanelW = screenW / 4;
    int rightPanelH = screenH;
    int rightPanelX = leftPanelW + canvasW;
    
    // Create widgets
    LeftTelemetryPanel leftPanel(0, 0, leftPanelW, leftPanelH);
    RaceLineWidget raceLineCanvas(canvasX, canvasY, canvasW, canvasH);
    RightTelemetryPanel rightPanel(rightPanelX, 0, rightPanelW, rightPanelH);
    
    win.end();
    win.show();

    // Timer to refresh GUI at 20 FPS
    Fl::add_timeout(0.05, refresh_cb, &win);

    Fl::run();

    listenerThread.join();
    return 0;
}
