// peer.cc
#include "peer.h"
#include "ns3/log.h"
#include "ns3/simulator.h"
#include "ns3/inet-socket-address.h"
#include "ns3/udp-socket-factory.h"
#include "ns3/internet-module.h"
#include "ns3/mobility-model.h"


// Define logging component for the peer
NS_LOG_COMPONENT_DEFINE("Peer");

/// Size of each file piece in bytes (simulated content)
static const uint32_t PIECE_SIZE_BYTES = 1024; // 1 KB The size of each piece


/**
 * Get the TypeId for the Peer class.
 * This is required by ns-3's object model system for type registration
 * and object creation capabilities.
 */
TypeId Peer::GetTypeId() {
  static TypeId tid = TypeId("Peer")
    .SetParent<Object>()      // Inherits from ns3::Object
    .AddConstructor<Peer>();  // Allows creation via CreateObject<Peer>()
  return tid;
}

/**
 * Default constructor required by ns-3's object model system.
 * Not intended for direct use - only needed for TypeId registration
 * and object factory support.
 */
Peer::Peer() : m_id(0), m_position(Vector(0, 0, 0)), m_tracker(nullptr) {
  // This constructor is only needed for NS-3's AddConstructor
  NS_LOG_INFO("Default Peer constructed (for TypeId)");
}

/**
 * Main constructor for creating functional peer instances.
 * Initializes a peer with specific identity, position, and tracker reference.
 * 
 * @param id Unique identifier for this peer
 * @param position Physical position in the simulation space
 * @param tracker Reference to the tracker that manages piece information
 */
Peer::Peer(uint32_t id, Vector position, Ptr<Tracker> tracker)
    : m_id(id), m_position(position), m_tracker(tracker), m_socket(nullptr) {
      NS_LOG_INFO("Peer " << id << " constructed");
}

/**
 * Get the unique ID of this peer.
 * 
 * @return Peer ID as unsigned 32-bit integer
 */
uint32_t Peer::GetId() const {
  return m_id;
}

/**
 * Get the current physical position of this peer from mobility model.
 * 
 * @return Position vector from the node's mobility model
 */
Vector Peer::GetPosition() const {
  Ptr<MobilityModel> mobility = GetObject<Node>()->GetObject<MobilityModel>();
  return mobility->GetPosition();
}

/**
 * Add a piece to this peer's collection and update the tracker.
 * 
 * @param pieceId ID of the piece to add to local collection
 */
void Peer::AddPiece(uint32_t pieceId) {
  m_pieces.insert(pieceId);  // Add to local set of pieces
  m_tracker->UpdatePiece(m_id, pieceId);  // Inform tracker about the new piece
}

/**
 * Check if this peer has a specific piece in its collection.
 * 
 * @param pieceId ID of the piece to check for availability
 * @return True if the peer has the piece, false otherwise
 */
bool Peer::HasPiece(uint32_t pieceId) const {
  return m_pieces.find(pieceId) != m_pieces.end();
}

/**
 * Handle receiving a piece from another peer.
 * Processes incoming pieces and updates local state and tracker.
 * 
 * @param fromPeerId ID of the peer sending the piece
 * @param pieceId ID of the piece being received
 */
void Peer::ReceivePiece(uint32_t fromPeerId, uint32_t pieceId) {
  if (!HasPiece(pieceId)) {
    AddPiece(pieceId);
    m_tracker->UpdatePiece(0, pieceId);
    m_tracker->UpdatePiece(m_id, pieceId);
    NS_LOG_INFO("Peer " << m_id << " received and stored piece " << pieceId
                        << " from Peer " << fromPeerId);
  }
}

/**
 * Get the complete set of pieces this peer currently possesses.
 * 
 * @return Set of piece IDs that this peer has acquired
 */
std::set<uint32_t> Peer::GetPieces() const {
  return m_pieces;
}

/**
 * Try to share all available pieces with neighbors who need them.
 * This implements the core BitTorrent sharing logic by identifying
 * which neighbors need which pieces and sending them accordingly.
 * 
 * @param neighbors List of peer objects that are neighbors to this peer
 */
void Peer::AttemptToShare(const std::vector<Ptr<Peer>> &neighbors) {
  // For each piece this peer has
  for (uint32_t pieceId : m_pieces) {
    // Extract just the IDs from the neighbor objects
    std::vector<uint32_t> neighborIds;
    for (auto neighbor : neighbors) {
      neighborIds.push_back(neighbor->GetId());
    }

    // Ask the tracker which neighbors are missing this piece
    std::set<uint32_t> missingPeers = m_tracker->GetPeersMissingPiece(neighborIds, pieceId);
    
    // Send the piece to each neighbor that needs it
    for (auto neighbor : neighbors) {
      if (missingPeers.find(neighbor->GetId()) != missingPeers.end()) {
        Ptr<Node> neighborNode = neighbor->GetObject<Node>();
        Ptr<Ipv4> ipv4 = neighborNode->GetObject<Ipv4>();
        if (ipv4 == nullptr) {
          NS_LOG_ERROR("Neighbor " << neighbor->GetId() << " has no Ipv4 object");
          continue;
        }
        
        if (ipv4->GetNInterfaces() <= 1 || ipv4->GetNAddresses(1) == 0) {
          NS_LOG_ERROR("Neighbor " << neighbor->GetId() << " has no usable address on interface 1");
          continue;
        }
        
        Ipv4Address addr = ipv4->GetAddress(1, 0).GetLocal();        

        uint16_t port = 9000 + neighbor->GetId(); // Same port pattern

        // Create a buffer with size = piece ID (4 bytes) + data
        uint8_t *buffer = new uint8_t[PIECE_SIZE_BYTES + sizeof(pieceId)];
        memcpy(buffer, &pieceId, sizeof(pieceId));  // First 4 bytes: piece ID

        // Fill remaining buffer with dummy data (simulate real content)
        memset(buffer + sizeof(pieceId), 0xab, PIECE_SIZE_BYTES); // e.g., fill with 0xab

        Ptr<Packet> packet = Create<Packet>(buffer, PIECE_SIZE_BYTES + sizeof(pieceId));
        delete[] buffer;

        m_socket->SendTo(packet, 0, InetSocketAddress(addr, port));

        NS_LOG_INFO("Time " << Simulator::Now().GetSeconds()
                            << "s: Peer " << m_id << " sent piece " << pieceId
                            << " to Peer " << neighbor->GetId());
      }
    }
  }
}

/**
 * Handle incoming packet reception on the UDP socket.
 * Processes received packets to extract piece information and update state.
 * 
 * @param socket The socket that received the data
 */
void Peer::HandleReceive(Ptr<Socket> socket) {
  Ptr<Packet> packet;
  Address from;
  while ((packet = socket->RecvFrom(from))) {
    uint8_t *buffer = new uint8_t[packet->GetSize()];
    packet->CopyData(buffer, packet->GetSize());
    NS_LOG_INFO("Peer " << m_id << " received packet of size " << packet->GetSize());

    // Extract the first 4 bytes as the piece ID
    uint32_t pieceId;
    memcpy(&pieceId, buffer, sizeof(pieceId));

    // Extract fromPeerId from the sender address (based on port)
    InetSocketAddress addr = InetSocketAddress::ConvertFrom(from);
    uint32_t fromPeerId = addr.GetPort() - 9000;

    // Simulate bandwidth cost: count received data
    uint32_t dataSize = packet->GetSize() - sizeof(pieceId);

    // Log it
    NS_LOG_INFO("Peer " << m_id << " received piece " << pieceId
                        << " of size " << dataSize << " bytes from Peer " << fromPeerId);

    ReceivePiece(fromPeerId, pieceId);
    delete[] buffer;
  }
}

/**
 * Schedule periodic sharing attempts with neighbors.
 * Sets up recurring events to simulate continuous BitTorrent sharing behavior.
 * 
 * @param neighbors List of peer objects that are neighbors to this peer
 * @param interval Time between sharing attempts
 */
void Peer::StartSharingSchedule(Time interval) {
  Simulator::Schedule(interval, [this, interval]() {
    uint32_t id = this->GetId();

    // Fetch updated neighbors from global neighborMap
    auto it = neighborMap.find(id);
    if (it != neighborMap.end()) {
      std::vector<Ptr<Peer>> currentNeighbors = it->second;
      this->AttemptToShare(currentNeighbors);  // Share with latest neighbors
    } else {
      NS_LOG_WARN("Peer " << id << " has no entry in neighborMap.");
    }

    // Schedule next round
    this->StartSharingSchedule(interval);
  });
}

/**
 * Initialize the UDP socket for peer-to-peer communication.
 * Sets up the socket for sending and receiving pieces with other peers.
 */
void Peer::InitializeSocket() {
  Ptr<Node> node = this->GetObject<Node>();
  NS_ASSERT_MSG(node, "Peer::InitializeSocket: node is null");

  TypeId tid = TypeId::LookupByName("ns3::UdpSocketFactory");
  m_socket = Socket::CreateSocket(node, tid);

  InetSocketAddress local = InetSocketAddress(Ipv4Address::GetAny(), 9000 + m_id);
  m_socket->Bind(local);
  m_socket->SetRecvCallback(MakeCallback(&Peer::HandleReceive, this));
}