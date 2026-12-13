#pragma once
#include "ClientACL.h"

// Shared stock repeater login semantics. Trace clients use the anonymous login
// protocol to introduce their full key; this helper never selects a send route.
inline ClientInfo* authenticateRepeaterClient(ClientACL& acl,const mesh::Identity& sender,
    const uint8_t* secret,uint32_t timestamp,uint32_t activity,const char* supplied,
    const char* admin_password,const char* guest_password,bool& persist,const char* ro_password="") {
  persist=false;
  ClientInfo* client = NULL;
  if (supplied[0] == 0) {   // blank password, just check if sender is in ACL
    client = acl.getClient(sender.pub_key, PUB_KEY_SIZE);
    if (client == NULL) {
    #if MESH_DEBUG
      MESH_DEBUG_PRINTLN("Login, sender not in ACL");
    #endif
    }
  }
  if (client == NULL) {
    uint8_t perms;
    if (strcmp(supplied, admin_password) == 0) { // check for valid admin password
      perms = PERM_ACL_ADMIN;
    } else if (ro_password[0] && strcmp(supplied, ro_password) == 0) {
      perms = PERM_ACL_READ_ONLY;
    } else if (strcmp(supplied, guest_password) == 0) { // check guest password
      perms = PERM_ACL_GUEST;
    } else {
#if MESH_DEBUG
      MESH_DEBUG_PRINTLN("Invalid password: %s", supplied);
#endif
      return nullptr;
    }

    bool shared_pw = perms != PERM_ACL_ADMIN;
    client = acl.putClient(sender, 0, shared_pw);  // add to contacts (if not already known)
    if (client == NULL) return nullptr;
    if (timestamp <= client->last_timestamp) {
      MESH_DEBUG_PRINTLN("Possible login replay attack!");
      return nullptr;  // FATAL: client table is full -OR- replay attack
    }

    MESH_DEBUG_PRINTLN("Login success!");
    client->last_timestamp = timestamp;
    if (!shared_pw || client->permissions == 0 || client->shared_login) {  // shared passwords don't change saved entries
      client->permissions &= ~PERM_ACL_ROLE_MASK;
      client->permissions |= perms;
      client->shared_login = shared_pw;
    }
    memcpy(client->shared_secret, secret, PUB_KEY_SIZE);

    if (!shared_pw) {   // keep number of FS writes to a minimum
      persist = true;
    }
  }
  client->last_activity = activity;
  return client;
}
inline uint8_t encodeRepeaterLoginReply(uint8_t* output,const ClientInfo& client,
                                       uint32_t server_time,const uint8_t nonce[4],uint8_t version) {
  memcpy(output,&server_time,4); output[4]=0; output[5]=0;
  output[6]=client.isAdmin()?1:0; output[7]=client.permissions;
  memcpy(output+8,nonce,4); output[12]=version; return 13;
}
inline bool isFreshRepeaterRequest(const ClientInfo& client,uint32_t timestamp) {
  return timestamp>client.last_req_timestamp;
}
inline void commitRepeaterRequest(ClientInfo& client,uint32_t timestamp,uint32_t activity) {
  client.last_req_timestamp=timestamp; client.last_activity=activity;
}
