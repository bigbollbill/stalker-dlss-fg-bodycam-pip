#pragma once

#include "inventory_item_object.h"

class CActor;
bool TetrisCanAcquireItem(CActor& actor, CGameObject& item);
bool TetrisSlotFirstItem(CInventoryItem& item);
u16 TetrisPickupSlot(CActor& actor, CInventoryItem& item);
constexpr u32 TetrisSlotPickupMarker = 0x54534c54;

class CContainerItem : public CInventoryItemObject
{
public:
    BOOL net_Spawn(CSE_Abstract* entity) override;
    void OnEvent(NET_Packet& packet, u16 type) override;
    void net_Relcase(CObject* object) override;
    float Weight() const override;
    static bool IsContainerEntity(const CSE_Abstract& entity);
    bool HasContainerChild(u16 id) const;
    bool SupportsContents() const { return ContainerContentsEnabled(); }
    CActor* CarryingActor() const;

protected:
    virtual bool ContainerContentsEnabled() const { return true; }

private:
    xr_vector<u16> m_container_children;
};
