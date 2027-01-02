#include "stdafx.h"
#include "ContainerItem.h"
#include "Actor.h"
#include "ActorBackpack.h"
#include "Inventory.h"
#include "level.h"
#include "xrMessages.h"
#include "xrServer_Objects.h"
#include "clsid_game.h"

bool CContainerItem::IsContainerEntity(const CSE_Abstract& entity)
{
	return entity.m_tClassID == CLSID_EQUIPMENT_BACKPACK;
}

bool TetrisSlotFirstItem(CInventoryItem& item)
{
	const auto slot = item.BaseSlot();
	return slot == KNIFE_SLOT || slot == INV_SLOT_2 || slot == INV_SLOT_3 || slot == GRENADE_SLOT ||
		slot == OUTFIT_SLOT || slot == HELMET_SLOT || slot == BACKPACK_SLOT || slot == CUSTOM_SLOT_2;
}

bool TetrisCanAcquireItem(CActor& actor, CGameObject& item)
{
	if (!IsGameTypeSingle() || !strstr(Core.Params, "-dbg"))
		return true;
	auto* inventory_item = smart_cast<CInventoryItem*>(&item);
	if (!inventory_item)
		return true;

	if (TetrisSlotFirstItem(*inventory_item) && TetrisPickupSlot(actor, *inventory_item) != NO_ACTIVE_SLOT)
		return true;

	const auto* equipped = smart_cast<CBackpack*>(actor.inventory().ItemFromSlot(BACKPACK_SLOT));
	if (equipped && equipped->SupportsContents())
		return true;

	if (actor.inventory().LastSlot() >= CUSTOM_SLOT_2)
	{
		const auto* rig = smart_cast<CContainerItem*>(actor.inventory().ItemFromSlot(CUSTOM_SLOT_2));
		if (rig && rig->SupportsContents())
			return true;
	}
	return false;
}

u16 TetrisPickupSlot(CActor& actor, CInventoryItem& item)
{
	auto& inventory = actor.inventory();
	const auto preferred = item.BaseSlot();
	if (preferred == NO_ACTIVE_SLOT || preferred > inventory.LastSlot())
		return NO_ACTIVE_SLOT;
	if (inventory.CanPutInSlot(&item, preferred))
		return preferred;

	if (preferred == INV_SLOT_2 || preferred == INV_SLOT_3)
	{
		const auto alternate = preferred == INV_SLOT_2 ? INV_SLOT_3 : INV_SLOT_2;
		if (inventory.CanPutInSlot(&item, alternate))
			return alternate;
	}
	return NO_ACTIVE_SLOT;
}

BOOL CContainerItem::net_Spawn(CSE_Abstract* entity)
{
    m_container_children.clear();
    return CInventoryItemObject::net_Spawn(entity);
}

bool CContainerItem::HasContainerChild(u16 id) const
{
	return std::find(m_container_children.begin(), m_container_children.end(), id) != m_container_children.end();
}

CActor* CContainerItem::CarryingActor() const
{
	if (!ContainerContentsEnabled())
		return nullptr;

	auto* owner = H_Parent();
	while (owner && smart_cast<CContainerItem*>(owner))
		owner = owner->H_Parent();
	return smart_cast<CActor*>(owner);
}

void CContainerItem::OnEvent(NET_Packet& packet, u16 type)
{
	CInventoryItemObject::OnEvent(packet, type);
	if (!ContainerContentsEnabled())
		return;

	auto* actor = CarryingActor();

	switch (type)
	{
	case GE_TRADE_BUY:
	case GE_OWNERSHIP_TAKE:
	{
		const u16 id = packet.r_u16();
		auto* object = Level().Objects.net_Find(id);
		if (!object || object == this || object->H_Parent() || HasContainerChild(id) ||
			!smart_cast<CInventoryItem*>(object))
			return;
		m_container_children.push_back(id);
		object->H_SetParent(this);
		object->setVisible(FALSE);
		object->setEnabled(FALSE);
		break;
	}
	case GE_TRADE_SELL:
	case GE_OWNERSHIP_REJECT:
	{
		const u16 id = packet.r_u16();
		auto* object = Level().Objects.net_Find(id);
		const auto child = std::find(m_container_children.begin(), m_container_children.end(), id);
		if (child == m_container_children.end())
			return;
		m_container_children.erase(child);
		const bool destroying = !packet.r_eof() && packet.r_u8();
		if (object && object->H_Parent() == this)
		{
			object->H_SetParent(nullptr, type == GE_TRADE_SELL || destroying);
			if (actor && type == GE_OWNERSHIP_REJECT && !destroying)
			{
				Level().m_feel_deny.feel_touch_deny(object, 1000);
				if (auto* backpack = smart_cast<CBackpack*>(object))
					backpack->SyncDroppedLocation();
			}
		}
		break;
	}
	default:
		return;
	}

	if (actor)
	{
		actor->inventory().CalcTotalWeight();
		actor->inventory().InvalidateState();
	}
}

void CContainerItem::net_Relcase(CObject* object)
{
	const auto child = std::find(m_container_children.begin(), m_container_children.end(), object->ID());
	if (child != m_container_children.end())
		m_container_children.erase(child);
	CInventoryItemObject::net_Relcase(object);
}

float CContainerItem::Weight() const
{
	float weight = CInventoryItemObject::Weight();
	for (const u16 id : m_container_children)
	{
		if (const auto* item = smart_cast<CInventoryItem*>(Level().Objects.net_Find(id)))
			weight += item->Weight();
	}
	return weight;
}
