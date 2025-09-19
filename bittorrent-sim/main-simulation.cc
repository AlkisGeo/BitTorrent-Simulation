#include "ns3/core-module.h"       // Core functionality of ns-3
#include "ns3/internet-module.h"   // Internet protocols and models
#include "ns3/network-module.h"    // Network configuration utilities
#include "ns3/mobility-module.h"   // Handles node positions and movement
#include "ns3/visualizer-module.h" // For visualization capabilities
#include "ns3/wifi-module.h"       // CSMA network model
#include "peer.h"                  // Custom Peer class for BitTorrent simulation
#include "tracker.h"               // Custom Tracker class for BitTorrent simulation

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

using namespace ns3;

// Define logging component for this file
NS_LOG_COMPONENT_DEFINE("MainSim");

// Simulation constants
static constexpr uint32_t NUM_PEERS = 100;      // Total number of peers in the network
static constexpr uint32_t NUM_PIECES = 10;      // Number of pieces the file is split into
static constexpr uint32_t NEIGHBOR_COUNT = 10;  // Number of neighbor peers each peer connects to

// Global variables
std::vector<Ptr<Peer>> peers;                              // List of all peers in the simulation
std::map<uint32_t, std::vector<Ptr<Peer>>> neighborMap;    // Maps each peer ID to its list of neighbors

/**
 * Calculate Euclidean distance between two points in 2D space.
 * Used to determine proximity between peers for neighbor selection.
 * 
 * @param a First position vector
 * @param b Second position vector
 * @return Euclidean distance between the two positions
 */
double Distance(const Vector &a, const Vector &b) {
  return std::sqrt(std::pow(a.x - b.x, 2) + std::pow(a.y - b.y, 2));
}

/**
 * Finds the nearest neighbors for each peer based on physical proximity.
 * This simulates the network topology where closer peers have better connections
 * and are more likely to communicate efficiently in the BitTorrent network.
 */
void FindNearestNeighbors() {
  for (const auto &peer : peers) {
    std::vector<std::pair<double, Ptr<Peer>>> distances;
    // Calculate distance to all other peers
    for (const auto &other : peers) {
      if (peer == other) continue; // Skip self
      distances.emplace_back(Distance(peer->GetPosition(), other->GetPosition()), other);
    }

    // Sort peers by distance (closest first)
    std::sort(distances.begin(), distances.end(),
              [](auto &a, auto &b) { return a.first < b.first; });

    // Take the NEIGHBOR_COUNT closest peers
    std::vector<Ptr<Peer>> nearest;
    for (size_t i = 0; i < NEIGHBOR_COUNT && i < distances.size(); ++i) {
      nearest.push_back(distances[i].second);
    }

    // Store the neighbor list for this peer
    neighborMap[peer->GetId()] = nearest;
  }
}

/**
 * Start the periodic sharing process for all peers.
 * Each peer will attempt to share its pieces with neighbors at regular intervals.
 * 
 * @param interval Time between sharing attempts for each peer
 */
void StartSharingAllPeers(Time interval) {
  for (const auto &peer : peers) {
    peer->StartSharingSchedule(interval);
  }
}

/**
 * Periodically check if all peers have completed downloading all pieces.
 * Stops the simulation when all peers have the complete file.
 * 
 * @param tracker The tracker object tracking piece distribution
 * @param totalPieces Total number of pieces in the file
 * @param checkInterval Time between completion checks
 */
void CheckCompletion(Ptr<Tracker> tracker, uint32_t totalPieces, Time checkInterval) {
  if (tracker->AllPeersComplete(totalPieces)) {
    // If all peers have all pieces, print success message and simulation time
    NS_LOG_UNCOND("🔄 Time " << Simulator::Now().GetSeconds()
                              << "s: " << tracker->CountCompletePeers(totalPieces) << " peers complete");
    NS_LOG_UNCOND("🎉 All peers have completed the file!");
    NS_LOG_UNCOND("⌛ Time: " << Simulator::Now().GetSeconds() << "s");
    NS_LOG_UNCOND("📦 Peers complete: " << tracker->CountCompletePeers(totalPieces));
    Simulator::Stop();
  } else {
    // Otherwise, print current progress and schedule another check
    uint32_t count = tracker->CountCompletePeers(totalPieces);
    NS_LOG_UNCOND("🔄 Time " << Simulator::Now().GetSeconds()
                              << "s: " << count << " peers complete");
    Simulator::Schedule(checkInterval, &CheckCompletion, tracker, totalPieces, checkInterval);
  }
}

/**
 * Periodically recompute the nearest neighbors for all peers.
 * Accounts for peer mobility by updating neighbor relationships over time.
 * 
 * @param interval Time between neighbor updates
 */
void UpdateNeighborsPeriodically(Time interval) {
  FindNearestNeighbors();  // Recalculate based on updated positions
  NS_LOG_INFO("🔁 Updated neighbors at time " << Simulator::Now().GetSeconds() << "s");
  
  // Re-schedule this function to run again
  Simulator::Schedule(interval, &UpdateNeighborsPeriodically, interval);
}

/**
 * Main function that sets up and runs the BitTorrent simulation.
 * Configures the network, creates peers, initializes the tracker,
 * and manages the simulation execution.
 */
int main(int argc, char *argv[]) {
  // Enable command-line argument parsing for runtime configuration
  CommandLine cmd;
  cmd.Parse(argc, argv);
  
  // Enable logging for the simulation components
  LogComponentEnable("MainSim", LOG_LEVEL_INFO);
  LogComponentEnable("Tracker", LOG_LEVEL_INFO);
  LogComponentEnable("Peer", LOG_LEVEL_INFO);

  NS_LOG_INFO("Simulation started");

  // Create all peer nodes
  NodeContainer nodes;
  nodes.Create(NUM_PEERS);
  
  // Create the WiFi channel for wireless communication
  YansWifiChannelHelper wifiChannel = YansWifiChannelHelper::Default();
  Ptr<YansWifiChannel> channel = wifiChannel.Create();

  // Create the WiFi physical layer helper
  YansWifiPhyHelper phy;
  phy.SetChannel(channel);

  // Create the MAC layer and WiFi helper
  WifiHelper wifi;
  wifi.SetRemoteStationManager("ns3::AarfWifiManager"); // Or "ns3::ConstantRateWifiManager"
  wifi.SetStandard(WIFI_STANDARD_80211b); // Or 80211g, etc.

  WifiMacHelper mac;
  mac.SetType("ns3::AdhocWifiMac"); // Ad-hoc peer-to-peer WiFi

  // Install WiFi devices on nodes
  NetDeviceContainer devices = wifi.Install(phy, mac, nodes);

  // Install Internet stack (needed for PyViz even without traffic)
  InternetStackHelper internet;
  internet.Install(nodes);  // instead of InstallAll()

  Ipv4AddressHelper address;
  address.SetBase("10.1.0.0", "255.255.255.0");
  Ipv4InterfaceContainer interfaces = address.Assign(devices);

  // Create the tracker that will manage piece information
  Ptr<Tracker> tracker = CreateObject<Tracker>();

  // Set up random number generation for peer positions
  std::mt19937 rng(42); // Fixed seed for reproducibility
  std::uniform_real_distribution<double> dist(0.0, 100.0);

  // Create peers with random positions in a 100x100 grid
  for (uint32_t i = 0; i < NUM_PEERS; ++i) {
    Ptr<Node> node = nodes.Get(i);

    Vector pos(dist(rng), dist(rng), 0.0);

    // Configure mobility model for peer movement
    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::RandomWalk2dMobilityModel",
                              "Bounds", RectangleValue(Rectangle(0.0, 100.0, 0.0, 100.0)),
                              "Distance", DoubleValue(5.0),   // Change direction after moving 5 meters
                              "Speed", StringValue("ns3::ConstantRandomVariable[Constant=5.0]"), // 5 m/s
                              "Direction", StringValue("ns3::UniformRandomVariable[Min=0.0|Max=6.283185]")); // radians
    
    mobility.SetPositionAllocator("ns3::RandomRectanglePositionAllocator",
                                  "X", StringValue("ns3::UniformRandomVariable[Min=0.0|Max=100.0]"),
                                  "Y", StringValue("ns3::UniformRandomVariable[Min=0.0|Max=100.0]"));
    
    mobility.Install(nodes);    

    // Create peer instance and associate with node
    Ptr<Peer> peer = Create<Peer>(i, pos, tracker);
    peer->AggregateObject(node);           // Associate the node
    peer->InitializeSocket();              // Create the socket    
    peers.push_back(peer);

    tracker->RegisterPeer(i);  // Ensures the tracker knows about this peer

    NS_LOG_INFO("Peer " << i << " at position " << pos);
  }

  // Initialize the first peer (seeder) with all pieces
  for (uint32_t i = 0; i < NUM_PIECES; ++i) {
    peers[0]->AddPiece(i);
  }

  // Determine the neighbors for each peer based on proximity
  // Initial neighbor discovery
  FindNearestNeighbors();

  // Start periodic neighbor updates
  Simulator::Schedule(Seconds(1.0), &UpdateNeighborsPeriodically, Seconds(1.0));

  
  // Start the periodic sharing process (every 1 second)
  StartSharingAllPeers(Seconds(1.0));

  // Schedule periodic checks for simulation completion
  Simulator::Schedule(Seconds(1.0), &CheckCompletion, tracker, NUM_PIECES, Seconds(1.0));

  // Set simulation duration and run
  Simulator::Stop(Seconds(30.0));
  Simulator::Run();
  Simulator::Destroy();

  // Print final piece distribution status
  tracker->PrintStatus();

  return 0;
}