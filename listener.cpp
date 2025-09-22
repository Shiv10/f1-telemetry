#include <iostream>
#include <vector>
#include <asio.hpp>

#include "f1_telemetry.h"

const char* LISTENING_IP = "192.168.1.7";
const int LISTENING_PORT = 20777;

void listenForPackets() {
    try {
        asio::io_context io_context;

        asio::ip::udp::endpoint listen_endpoint(
            asio::ip::address::from_string(LISTENING_IP), 
            LISTENING_PORT
        );

        asio::ip::udp::socket socket(io_context, listen_endpoint);

        std::cout << "Listening for packets on " << LISTENING_IP << ":" << LISTENING_PORT << std::endl;

        while (true) {
            std::vector<char> buffer(2048);

            asio::ip::udp::endpoint sender_endpoint;

            size_t bytes_received = socket.receive_from(
                asio::buffer(buffer), 
                sender_endpoint
            );

            // std::cout << "Received " << bytes_received << " bytes from " 
            //           << sender_endpoint.address().to_string() << std::endl;

            const PacketHeader* header = reinterpret_cast<const PacketHeader*>(buffer.data());

            std::cout << "Packet ID: " << static_cast<int>(header->m_packetID) << std::endl;
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

int main() {
    listenForPackets();
    return 0;
}