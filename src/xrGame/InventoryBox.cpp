#include "pch_script.h"
#include "InventoryBox.h"
#include "level.h"
#include "actor.h"
#include "game_object_space.h"

#include "script_callback_ex.h"
#include "script_game_object.h"
#include "ui/UIActorMenu.h"
#include "uigamecustom.h"
#include "inventory_item.h"

bool CInventoryBox::GridDiagnosticsEnabled()
{
	return strstr(Core.Params, "-dbg") != nullptr;
}

CInventoryBox::CInventoryBox()
{
	m_in_use = false;
	m_can_take = true;
	m_closed = false;
}

CInventoryBox::~CInventoryBox()
{
}

void CInventoryBox::OnEvent(NET_Packet& P, u16 type)
{
	inherited::OnEvent(P, type);

	switch (type)
	{
	case GE_TRADE_BUY:
	case GE_OWNERSHIP_TAKE:
		{
			u16 id;
			P.r_u16(id);
			CObject* itm = Level().Objects.net_Find(id);
			VERIFY(itm);
			m_items.push_back(id);
			itm->H_SetParent(this);
			itm->setVisible(FALSE);
			itm->setEnabled(FALSE);

			CInventoryItem* pIItem = smart_cast<CInventoryItem*>(itm);
			VERIFY(pIItem);
			if (IsGridStash() && GridDiagnosticsEnabled())
				Msg("* [Grid box] Ownership added box=%d item=%d event=%u contents=%zu",
					ID(), id, static_cast<unsigned>(type), m_items.size());
			NotifyItemAdded(pIItem);
		}
		break;

	case GE_TRADE_SELL:
	case GE_OWNERSHIP_REJECT:
		{
			u16 id;
			P.r_u16(id);
			CObject* itm = Level().Objects.net_Find(id);
			// The item's client spawn may still be deferred by spawn antifreeze.
			if (!itm)
				break;
			xr_vector<u16>::iterator it;
			it = std::find(m_items.begin(), m_items.end(), id);
			VERIFY(it!=m_items.end());
			if (it != m_items.end())
				m_items.erase(it);
			m_grid.Remove(id);
			if (IsGridStash() && GridDiagnosticsEnabled())
				Msg("* [Grid box] Ownership removed box=%d item=%d event=%u contents=%zu",
					ID(), id, static_cast<unsigned>(type), m_items.size());
			// Spawn antifreeze may still hold the item's M_SPAWN, so the client never had it
			if (!itm)
				break;

			bool just_before_destroy = !P.r_eof() && P.r_u8();
			bool dont_create_shell = (type == GE_TRADE_SELL) || just_before_destroy;

			itm->H_SetParent(NULL, dont_create_shell);

			if (m_in_use)
			{
				CGameObject* GO = smart_cast<CGameObject*>(itm);
				Actor()->callback(GameObject::eInvBoxItemTake)(this->lua_game_object(), GO->lua_game_object());
			}
		}
		break;
	};
}

void CInventoryBox::NotifyItemAdded(PIItem item)
{
	auto* ui = CurrentGameUI();
	if (!ui)
		return;
	auto& menu = ui->GetActorMenu();
	if (menu.GetMenuMode() != mmDeadBodySearch || menu.GetInvBox() != this)
		return;
	if (IsGridStash())
		menu.OnGridBoxItemAdded(item);
	else
		ui->OnInventoryAction(item, GE_OWNERSHIP_TAKE);
}

void CInventoryBox::UpdateCL()
{
	inherited::UpdateCL();
}

void CInventoryBox::net_Destroy()
{
	m_grid.Clear();
	inherited::net_Destroy();
}

#include "../xrServerEntities/xrServer_Objects_Alife.h"

BOOL CInventoryBox::net_Spawn(CSE_Abstract* DC)
{
	if (!inherited::net_Spawn(DC)) return FALSE;

	m_grid_stash = xr_strcmp(cNameSect().c_str(), "grid_test_box") == 0;
	setVisible(TRUE);
	setEnabled(TRUE);
	set_tip_text("inventory_box_use");

	CSE_ALifeInventoryBox* pSE_box = smart_cast<CSE_ALifeInventoryBox*>(DC);
	if (/*IsGameTypeSingle() &&*/ pSE_box)
	{
		m_can_take = pSE_box->m_can_take;
		m_closed = pSE_box->m_closed;
		set_tip_text(pSE_box->m_tip_text.c_str());
	}
	if (m_grid_stash && !m_closed)
		set_tip_text("st_grid_test_box_use");

	if (m_grid_stash && GridDiagnosticsEnabled())
		Msg("* [Grid box] Spawn box=%d section=%s server_section=%s mesh=%s visual_loaded=%d closed=%d can_take=%d",
			ID(), cNameSect().c_str(), DC->s_name.c_str(), cNameVisual().c_str(), Visual() != nullptr, m_closed, m_can_take);

	return TRUE;
}

void CInventoryBox::net_Relcase(CObject* O)
{
	m_grid.Remove(O->ID());
	inherited::net_Relcase(O);
}

bool CInventoryBox::PlaceGridItem(PIItem item, Ivector2& position, bool exact)
{
	const auto size = item->GetInvGridRect().rb;
	auto fit = InventoryBoxGrid::FitResult::fits;
	if (exact)
	{
		const bool placed = m_grid.Place(item->object_id(), {position.x, position.y}, size.x, size.y, &fit);
		if (GridDiagnosticsEnabled())
		{
			const char* reasons[] = {"placed", "invalid footprint", "outside grid", "occupied"};
			Msg("* [Grid box] Exact box=%d item=%d section=%s size=%dx%d cell=(%d,%d) result=%s",
				ID(), item->object_id(), item->object().cNameSect().c_str(),
				size.x, size.y, position.x, position.y, reasons[static_cast<unsigned>(fit)]);
		}
		return placed;
	}
	const auto placed = m_grid.PlaceAutomatically(item->object_id(), size.x, size.y);
	if (GridDiagnosticsEnabled())
		Msg("* [Grid box] Auto box=%d item=%d section=%s size=%dx%d cell=(%d,%d) result=%s",
			ID(), item->object_id(), item->object().cNameSect().c_str(), size.x, size.y,
			placed ? placed->x : -1, placed ? placed->y : -1, placed ? "placed" : "no fitting cell");
	if (!placed)
		return false;
	position.set(placed->x, placed->y);
	return true;
}

#include "inventory_item.h"

void CInventoryBox::AddAvailableItems(TIItemContainer& items_container) const
{
	xr_vector<u16>::const_iterator it = m_items.begin();
	xr_vector<u16>::const_iterator it_e = m_items.end();

	for (; it != it_e; ++it)
	{
		PIItem itm = smart_cast<PIItem>(Level().Objects.net_Find(*it));
		VERIFY(itm);
		items_container.push_back(itm);
	}
}

void CInventoryBox::set_can_take(bool status)
{
	m_can_take = status;
	SE_update_status();
}

void CInventoryBox::set_closed(bool status, LPCSTR reason)
{
	m_closed = status;

	if (reason && xr_strlen(reason))
	{
		set_tip_text(reason);
	}
	else
	{
		set_tip_text(m_grid_stash && !m_closed ? "st_grid_test_box_use" : "inventory_box_use");
	}
	SE_update_status();
}

void CInventoryBox::SE_update_status()
{
	NET_Packet P;
	CGameObject::u_EventGen(P, GE_INV_BOX_STATUS, ID());
	P.w_u8((m_can_take) ? 1 : 0);
	P.w_u8((m_closed) ? 1 : 0);
	P.w_stringZ(tip_text());
	CGameObject::u_EventSend(P);
}
