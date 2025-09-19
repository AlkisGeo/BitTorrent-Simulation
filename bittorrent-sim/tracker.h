// tracker.h
#ifndef TRACKER_H
#define TRACKER_H

#include "ns3/core-module.h"
#include <map>
#include <set>
#include <vector>

using namespace ns3;

/**
 * Tracker class manages the distribution of file pieces among peers in a
 * BitTorrent-like simulation. It maintains a central registry of which
 * pieces each peer possesses, enabling efficient piece discovery and
 * distribution coordination among peers.
 */
class Tracker : public Object {
public:
  /**
   * Get the TypeId for the Tracker class.
   * Required by ns-3's object model system for type introspection,
   * object creation, and attribute system support.
   * 
   * @return TypeId object for the Tracker class
   */
  static TypeId GetTypeId(void);
  
  /**
   * Constructor for the Tracker.
   * Initializes the tracker with an empty peer-to-pieces mapping.
   */
  Tracker();
  
  /**
   * Register a new peer with the tracker.
   * Creates an empty entry for the peer to track their acquired pieces.
   * 
   * @param peerId Unique identifier for the peer to register
   */
  void RegisterPeer(uint32_t peerId);
  
  /**
   * Update the tracker when a peer receives a new piece.
   * If the peer is not registered, they will be automatically registered first.
   * 
   * @param peerId ID of the peer that received the piece
   * @param pieceId ID of the piece that was received
   */
  void UpdatePiece(uint32_t peerId, uint32_t pieceId);
  
  /**
   * Find which peers in a neighbor list are missing a specific piece.
   * This method helps in determining which peers should be offered
   * a piece when it becomes available from another peer.
   * 
   * @param neighbors List of peer IDs to check for piece availability
   * @param pieceId The piece ID to check for
   * @return Set of peer IDs that are missing the specified piece
   */
  std::set<uint32_t> GetPeersMissingPiece(const std::vector<uint32_t> &neighbors, uint32_t pieceId);

  /**
   * Print the current status of all peers and their pieces.
   * Outputs each peer's ID followed by the list of pieces they currently possess.
   * Primarily used for debugging and simulation status reporting.
   */
  void PrintStatus();

  /**
   * Count how many peers have completed downloading all pieces.
   * 
   * @param totalPieces The total number of pieces in the shared file
   * @return Count of peers that have all pieces (complete download)
   */
  uint32_t CountCompletePeers(uint32_t totalPieces) const;
  
  /**
   * Check if all registered peers have completed downloading all pieces.
   * 
   * @param totalPieces The total number of pieces in the shared file
   * @return True if all peers have all pieces, false otherwise
   */
  bool AllPeersComplete(uint32_t totalPieces) const;

private:
  /// Maps peer IDs to sets of piece IDs that each peer possesses
  /// Key: peerId (uint32_t), Value: set of piece IDs owned by the peer
  std::map<uint32_t, std::set<uint32_t>> m_peerPieces;
};

#endif // TRACKER_H