// peer.h
#ifndef PEER_H
#define PEER_H

#include "tracker.h"
#include "ns3/core-module.h"
#include "ns3/nstime.h"
#include "ns3/socket.h"
#include "ns3/address.h"

#include <set>
#include <vector>

using namespace ns3;

/**
 * Peer class represents a BitTorrent peer in the network simulation.
 * Each peer can possess pieces of a file and share them with neighboring peers,
 * implementing the core BitTorrent file sharing protocol behavior.
 */
class Peer : public Object {
public:
  /**
   * Get the TypeId for the Peer class.
   * Required by ns-3's object model system for type registration,
   * object creation, and attribute system support.
   */
  static TypeId GetTypeId(void);
  
  /**
   * Default constructor required by ns-3's object model system.
   * Primarily used for TypeId registration and object factory support.
   */
  Peer();
  
  /**
   * Main constructor for creating functional peer instances with specific attributes.
   * 
   * @param id Unique identifier for this peer
   * @param position Physical position in the simulation space
   * @param tracker Reference to the tracker that manages piece information
   */
  Peer(uint32_t id, Vector position, Ptr<Tracker> tracker);
  
  /**
   * Get the unique ID of this peer.
   * 
   * @return Peer ID as unsigned 32-bit integer
   */
  uint32_t GetId() const;
  
  /**
   * Get the current physical position of this peer from mobility model.
   * 
   * @return Position vector from the node's mobility model
   */
  Vector GetPosition() const;

  /**
   * Add a piece to this peer's collection and update the tracker.
   * 
   * @param pieceId ID of the piece to add to local collection
   */
  void AddPiece(uint32_t pieceId);
  
  /**
   * Check if this peer has a specific piece in its collection.
   * 
   * @param pieceId ID of the piece to check for availability
   * @return True if the peer has the piece, false otherwise
   */
  bool HasPiece(uint32_t pieceId) const;

  /**
   * Handle receiving a piece from another peer.
   * Processes incoming pieces and updates local state and tracker.
   * 
   * @param fromPeerId ID of the peer sending the piece
   * @param pieceId ID of the piece being received
   */
  void ReceivePiece(uint32_t fromPeerId, uint32_t pieceId);
  
  /**
   * Try to share all available pieces with neighbors who need them.
   * Implements the core BitTorrent sharing logic by identifying
   * which neighbors need which pieces and sending them accordingly.
   * 
   * @param neighbors List of peer objects that are within communication range
   */
  void AttemptToShare(const std::vector<Ptr<Peer>> &neighbors);

  /**
   * Get the complete set of pieces this peer currently possesses.
   * 
   * @return Set of piece IDs that this peer has acquired
   */
  std::set<uint32_t> GetPieces() const;

  /**
   * Schedule periodic sharing attempts with neighbors.
   * Sets up recurring events to simulate continuous BitTorrent sharing behavior.
   * 
   * @param interval Time duration between sharing attempts
   */
  void StartSharingSchedule(Time interval);

  /**
   * Initialize the UDP socket for peer-to-peer communication.
   * Must be called after the Node object has been aggregated to this peer.
   */
  void InitializeSocket(); 

private:
  uint32_t m_id;                // Unique identifier for this peer
  Vector m_position;            // Physical position in the simulation space
  std::set<uint32_t> m_pieces;  // Set of piece IDs this peer currently possesses
  Ptr<Tracker> m_tracker;       // Reference to the tracker that manages global piece information
  Ptr<Socket> m_socket;         // UDP socket for communication with other peers

  /**
   * Handle incoming packet reception on the UDP socket.
   * Callback method that processes received packets containing pieces.
   * 
   * @param socket The socket that received the data
   */
  void HandleReceive(Ptr<Socket> socket);

};

/**
 * Global mapping of peer IDs to their current list of neighboring peers.
 * Used to maintain and update neighbor relationships throughout the simulation.
 */
extern std::map<uint32_t, std::vector<ns3::Ptr<Peer>>> neighborMap;

#endif // PEER_H