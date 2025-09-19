// tracker.cc
#include "tracker.h"
#include "ns3/log.h"

// Define logging component for the tracker
NS_LOG_COMPONENT_DEFINE("Tracker");

/**
 * Get the TypeId for the Tracker class.
 * This method is required by ns-3's object model system to enable
 * type introspection, object creation, and attribute system support.
 * 
 * @return TypeId object for the Tracker class
 */
TypeId Tracker::GetTypeId() {
    static TypeId tid = TypeId("Tracker")
        .SetParent<Object>()        // Inherits from ns3::Object
        .AddConstructor<Tracker>(); // Allows creation via CreateObject<Tracker>()
    return tid;
}  

/**
 * Constructor for the Tracker.
 * Initializes the tracker that manages piece information across all peers
 * in the BitTorrent simulation. The tracker maintains a mapping of
 * peer IDs to their available pieces.
 */
Tracker::Tracker() {
    NS_LOG_INFO("Tracker initialized.");
}

/**
 * Register a new peer with the tracker.
 * Creates an empty set to track the pieces that this peer will acquire.
 * 
 * @param peerId Unique identifier for the peer to register
 */
void Tracker::RegisterPeer(uint32_t peerId) {
    if (m_peerPieces.find(peerId) == m_peerPieces.end()) {
        // If peer isn't already registered, create an empty set for its pieces
        m_peerPieces[peerId] = std::set<uint32_t>();
        NS_LOG_INFO("Registered peer " << peerId);
    }
}

/**
 * Update the tracker when a peer receives a new piece.
 * If the peer is not registered, it will be automatically registered first.
 * 
 * @param peerId ID of the peer that received the piece
 * @param pieceId ID of the piece that was received
 */
void Tracker::UpdatePiece(uint32_t peerId, uint32_t pieceId) {
    if (m_peerPieces.find(peerId) == m_peerPieces.end()) {
        NS_LOG_WARN("Peer " << peerId << " not registered in tracker. Auto-registering.");
        RegisterPeer(peerId);
    }
    // Add the piece to the peer's set of pieces
    m_peerPieces[peerId].insert(pieceId);
    NS_LOG_INFO("Peer " << peerId << " has received piece " << pieceId);
}

/**
 * Find which peers in a neighbor list are missing a specific piece.
 * This is used to determine which peers should receive a piece when
 * it becomes available from another peer.
 * 
 * @param neighbors List of peer IDs to check for the piece
 * @param pieceId The piece ID to check for availability
 * @return Set of peer IDs that are missing the specified piece
 */
std::set<uint32_t> Tracker::GetPeersMissingPiece(const std::vector<uint32_t> &neighbors, uint32_t pieceId) {
    std::set<uint32_t> result;
    for (uint32_t peerId : neighbors) {
        // If the peer doesn't have the piece, add it to the result set
        if (m_peerPieces[peerId].find(pieceId) == m_peerPieces[peerId].end()) {
            result.insert(peerId);
        }
    }
    return result;
}

/**
 * Print the current status of all peers and their pieces.
 * Used for debugging and final status reporting. Outputs each peer's
 * ID followed by the list of pieces they currently possess.
 */
void Tracker::PrintStatus() {
    NS_LOG_INFO("=== Tracker Status ===");
    for (const auto &entry : m_peerPieces) {
        std::ostringstream oss;
        oss << "Peer " << entry.first << ": Pieces [";
        for (uint32_t piece : entry.second) {
            oss << piece << " ";
        }
        oss << "]";
        NS_LOG_INFO(oss.str());
    }
}

/**
 * Count how many peers have all pieces (complete download).
 * 
 * @param totalPieces The total number of pieces in the file being shared
 * @return Count of peers that have all pieces (complete download)
 */
uint32_t Tracker::CountCompletePeers(uint32_t totalPieces) const {
    uint32_t count = 0;
    for (const auto &entry : m_peerPieces) {
      if (entry.second.size() == totalPieces) {
        count++;
      }
    }
    return count;
}
  
/**
 * Check if all peers have completed downloading all pieces.
 * 
 * @param totalPieces The total number of pieces in the file being shared
 * @return True if all registered peers have all pieces, false otherwise
 */
bool Tracker::AllPeersComplete(uint32_t totalPieces) const {
    for (const auto &entry : m_peerPieces) {
      if (entry.second.size() < totalPieces) {
        return false;
      }
    }
    return true;
}
