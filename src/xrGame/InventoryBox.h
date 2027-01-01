#pragma once
#include "inventory_space.h"
#include "GameObject.h"
#include "InventoryBoxGrid.h"
#include "script_export_space.h"

class CInventoryBox : public CGameObject
{
	typedef CGameObject inherited;

public:
	xr_vector<u16> m_items;

protected:
	bool m_in_use;
	bool m_can_take;
	bool m_closed;
	bool m_grid_stash = false;
	InventoryBoxGrid m_grid;

public:
	CInventoryBox();
	virtual ~CInventoryBox();

	virtual void OnEvent(NET_Packet& P, u16 type);
	virtual BOOL net_Spawn(CSE_Abstract* DC);
	virtual void net_Destroy();
	virtual void net_Relcase(CObject* O);
	void AddAvailableItems(TIItemContainer& items_container) const;
	bool IsGridStash() const { return m_grid_stash; }
	static bool GridDiagnosticsEnabled();
	bool PlaceGridItem(PIItem item, Ivector2& position, bool exact);
	IC bool IsEmpty() const { return m_items.empty(); }
	bool HasGridTransferItem(u16 id) const
	{
		return std::find(m_items.begin(), m_items.end(), id) != m_items.end();
	}
	virtual void UpdateCL();

	IC void set_in_use(bool status) { m_in_use = status; }
	IC bool in_use() const { return m_in_use; }

	void set_can_take(bool status);
	IC bool can_take() const { return m_can_take; }

	void set_closed(bool status, LPCSTR reason);
	IC bool closed() const { return m_closed; }

	virtual CInventoryBox* cast_inventory_box() { return this; }
	virtual CGameObject* cast_game_object() { return this; }

protected:
	void NotifyItemAdded(PIItem item);
	void SE_update_status();

	DECLARE_SCRIPT_REGISTER_FUNCTION
};
