#include "stdafx.h"
#include "UIActorMenu.h"
#include "UIDragDropListEx.h"
#include "UICharacterInfo.h"
#include "UIInventoryUtilities.h"
#include "UI3tButton.h"
#include "UICellItem.h"
#include "UICellItemFactory.h"
#include "UIFrameLineWnd.h"

#include "xrMessages.h"
#include "../alife_registry_wrappers.h"
#include "../GameObject.h"
#include "../InventoryOwner.h"
#include "../Inventory.h"
#include "../Inventory_item.h"
#include "../InventoryBox.h"
#include "../string_table.h"
#include "../ai/monsters/BaseMonster/base_monster.h"

void move_item_from_to(u16 from_id, u16 to_id, u16 what_id)
{
	NET_Packet P;
	CGameObject::u_EventGen(P, GE_TRADE_SELL, from_id);
	P.w_u16(what_id);
	CGameObject::u_EventSend(P);

	//другому инвентарю - взять вещь 
	CGameObject::u_EventGen(P, GE_TRADE_BUY, to_id);
	P.w_u16(what_id);
	CGameObject::u_EventSend(P);
}

bool move_item_check(PIItem itm, CInventoryOwner* from, CInventoryOwner* to, bool weight_check)
{
	if (weight_check)
	{
		float invWeight = to->inventory().CalcTotalWeight();
		float maxWeight = to->MaxCarryWeight();
		float itmWeight = itm->Weight();
		if (invWeight + itmWeight >= maxWeight)
		{
			return false;
		}
	}
	move_item_from_to(from->object_id(), to->object_id(), itm->object_id());
	return true;
}

// -------------------------------------------------------------------------------------------------

bool CUIActorMenu::IsGridBoxOpen() const
{
	return m_currMenuMode == mmDeadBodySearch && m_pInvBox && m_pInvBox->IsGridStash();
}

bool CUIActorMenu::OnInventoryListDrop(CUICellItem* item)
{
	if (!IsGridBoxOpen() || CUIDragDropListEx::m_drag_item->BackList() != m_pDeadBodyBagList)
		return OnItemDrop(item);

	InfoCurItem(nullptr);
	if (AllowItemDrops(GetListType(item->OwnerList()), iDeadBodyBag))
		ToDeadBodyBag(item, true);
	return true;
}

bool FindItemInList(CUIDragDropListEx* list, PIItem item, CUICellItem*& cell);

void CUIActorMenu::OnGridBoxItemAdded(PIItem item)
{
	CUICellItem* cell = nullptr;
	if (!FindItemInList(m_pDeadBodyBagList, item, cell))
		AddGridBoxCell(item);
	UpdateDeadBodyBag();
}

void CUIActorMenu::AddGridBoxCell(PIItem item)
{
	Ivector2 position;
	if (m_pInvBox->PlaceGridItem(item, position, false))
		m_pDeadBodyBagList->SetItem(create_cell_item(item), position);
}

void CUIActorMenu::RefreshGridBox()
{
	SetCurrentItem(nullptr);
	m_pDeadBodyBagList->ClearAll(true);
	TIItemContainer items;
	m_pInvBox->AddAvailableItems(items);
	for (auto* item : items)
		AddGridBoxCell(item);
	if (CInventoryBox::GridDiagnosticsEnabled())
		Msg("* [Grid box] Refresh box=%d contents=%zu visible=%u",
			m_pInvBox->ID(), items.size(), m_pDeadBodyBagList->ItemsCount());
	UpdateDeadBodyBag();
}

void CUIActorMenu::FilterDeadBodyList(int mode)
{
	if (IsGridBoxOpen())
	{
		RefreshGridBox();
		return;
	}

	m_pDeadBodyBagList->ClearAll(true);

	TIItemContainer items_list;
	if (m_pPartnerInvOwner)
	{
		m_pPartnerInvOwner->inventory().AddAvailableItems(items_list, false, m_pPartnerInvOwner->is_alive()); //true
		UpdatePartnerBag();
	}
	else
	{
		VERIFY(m_pInvBox);
		m_pInvBox->set_in_use(true);
		m_pInvBox->AddAvailableItems(items_list);
	}

	std::sort(items_list.begin(), items_list.end(), InventoryUtilities::GreaterRoomInRuck);

	TIItemContainer::iterator it = items_list.begin();
	TIItemContainer::iterator it_e = items_list.end();
	for (; it != it_e; ++it)
	{
		PIItem iitm = *it;
		int kinds = _GetItemCount(m_sort_kinds[mode]);

		if (0 == xr_strcmp(m_sort_kinds[mode], "s_all"))
		{
			CUICellItem* itm = create_cell_item(*it);
			m_pDeadBodyBagList->SetItem(itm);
		}
		else
		{
			for (int i = 0; i < kinds; i++)
			{
				string256 kind;
				_GetItem(m_sort_kinds[mode], i, kind);

				if (iitm->m_kind != NULL && iitm->m_kind.equal(kind))
				{
					CUICellItem* itm = create_cell_item(*it);
					m_pDeadBodyBagList->SetItem(itm);
				}
			}
		}
	}

	UpdateDeadBodyBag();
}

void CUIActorMenu::InitGridBoxPane()
{
	auto* list = m_pDeadBodyBagList;
	m_grid_box_original_capacity = list->CellsCapacity();
	m_grid_box_auto_grow = list->IsAutoGrow();
	m_grid_box_grouping = list->IsGrouping();
	m_grid_box_vertical = list->GetVerticalPlacement();
	m_grid_box_original_color = list->back_color;
	list->SetAutoGrow(false);
	list->SetGrouping(false);
	list->SetVerticalPlacement(false);
	list->SetStartCellsCapacity(Ivector2().set(InventoryBoxGrid::columns, InventoryBoxGrid::rows));
	list->back_color = 0xFFFFFFFF;
	const bool has_texture = FS.exist("$game_textures$", "ui\\ui_grid_test_box.dds") != nullptr;
	list->SetCellTexture(has_texture ? "ui\\ui_grid_test_box" : nullptr);
	if (CInventoryBox::GridDiagnosticsEnabled())
	{
		const auto capacity = list->CellsCapacity();
		Msg("* [Grid box] Pane box=%d size=%dx%d stock=%dx%d grouping=%d autogrow=%d custom_texture=%d",
			m_pInvBox->ID(), capacity.x, capacity.y, m_grid_box_original_capacity.x,
			m_grid_box_original_capacity.y, list->IsGrouping(), list->IsAutoGrow(), has_texture);
	}
	m_pInvBox->set_in_use(true);
	RefreshGridBox();
}

void CUIActorMenu::InitDeadBodySearchMode()
{
	m_pDeadBodyBagList->Show(true);
	m_LeftBackground->Show(true);
	m_PartnerBottomInfo->Show(true);
	m_PartnerWeight->Show(true);
	m_takeall_button->Show(true);
	m_putall_button->Show(true);

	if (m_pPartnerInvOwner)
	{
		m_PartnerCharacterInfo->Show(true);
	}
	else
	{
		m_PartnerCharacterInfo->Show(false);
	}

	InitInventoryContents(m_pInventoryBagList);

	const bool grid_box = IsGridBoxOpen();
	if (m_pInvBox && CInventoryBox::GridDiagnosticsEnabled())
		Msg("* [Grid box] Opening %s (id %u), grid mode %s",
			m_pInvBox->cNameSect().c_str(), static_cast<unsigned>(m_pInvBox->ID()), grid_box ? "on" : "off");

	if (grid_box)
	{
		InitGridBoxPane();
		return;
	}

	TIItemContainer items_list;
	if (m_pPartnerInvOwner)
	{
		m_pPartnerInvOwner->inventory().AddAvailableItems(items_list, false, m_pPartnerInvOwner->is_alive()); //true
		UpdatePartnerBag();
	}
	else
	{
		VERIFY(m_pInvBox);
		m_pInvBox->set_in_use(true);
		m_pInvBox->AddAvailableItems(items_list);
	}

	std::sort(items_list.begin(), items_list.end(), InventoryUtilities::GreaterRoomInRuck);

	TIItemContainer::iterator it = items_list.begin();
	TIItemContainer::iterator it_e = items_list.end();
	for (; it != it_e; ++it)
	{
		CUICellItem* itm = create_cell_item(*it);
		m_pDeadBodyBagList->SetItem(itm);
	}

	CBaseMonster* monster = smart_cast<CBaseMonster*>(m_pPartnerInvOwner);

	//only for partner, box = no, monster = no
	if (m_pPartnerInvOwner && !monster && !m_pPartnerInvOwner->is_alive())
	{
		CInfoPortionWrapper known_info_registry;
		known_info_registry.registry().init(m_pPartnerInvOwner->object_id());
		KNOWN_INFO_VECTOR& known_infos = known_info_registry.registry().objects();

		KNOWN_INFO_VECTOR_IT it = known_infos.begin();
		for (int i = 0; it != known_infos.end(); ++it, ++i)
		{
			NET_Packet P;
			CGameObject::u_EventGen(P, GE_INFO_TRANSFER, m_pActorInvOwner->object_id());
			P.w_u16(0);
			P.w_stringZ(*it);
			P.w_u8(1);
			CGameObject::u_EventSend(P);
		}
		known_infos.clear();
	}
	UpdateDeadBodyBag();
}

void CUIActorMenu::DeInitDeadBodySearchMode()
{
	m_pDeadBodyBagList->Show(false);
	m_PartnerCharacterInfo->Show(false);
	m_LeftBackground->Show(false);
	m_PartnerBottomInfo->Show(false);
	m_PartnerWeight->Show(false);
	m_takeall_button->Show(false);
	m_putall_button->Show(false);

	if (m_pInvBox)
	{
		if (m_pInvBox->IsGridStash())
		{
			if (CInventoryBox::GridDiagnosticsEnabled())
				Msg("* [Grid box] Closing box=%d visible=%u", m_pInvBox->ID(), m_pDeadBodyBagList->ItemsCount());
			m_pDeadBodyBagList->ClearAll(true);
			m_pDeadBodyBagList->SetStartCellsCapacity(m_grid_box_original_capacity);
			m_pDeadBodyBagList->SetAutoGrow(m_grid_box_auto_grow);
			m_pDeadBodyBagList->SetGrouping(m_grid_box_grouping);
			m_pDeadBodyBagList->SetVerticalPlacement(m_grid_box_vertical);
			m_pDeadBodyBagList->back_color = m_grid_box_original_color;
			m_pDeadBodyBagList->SetCellTexture(nullptr);
		}
		m_pInvBox->set_in_use(false);
	}
}

bool CUIActorMenu::MoveToGridBox(CUICellItem* cell, bool use_cursor_position)
{
	auto* item = static_cast<PIItem>(cell->m_pData);
	if (!m_pInvBox->can_take() || item->IsQuestItem())
	{
		if (CInventoryBox::GridDiagnosticsEnabled())
			Msg("* [Grid box] Transfer denied box=%d item=%d reason=%s", m_pInvBox->ID(),
				item->object_id(), item->IsQuestItem() ? "quest item" : "box access disabled");
		return false;
	}

	auto* source = cell->OwnerList();
	Ivector2 position;
	if (use_cursor_position)
		position = m_pDeadBodyBagList->PickCell(source->GetDragItemPosition());
	if (!m_pInvBox->PlaceGridItem(item, position, use_cursor_position))
		return false;

	const bool reposition = source == m_pDeadBodyBagList;
	m_pDeadBodyBagList->SetItem(source->RemoveItem(cell, reposition), position);
	if (CInventoryBox::GridDiagnosticsEnabled())
		Msg("* [Grid box] Drop box=%d item=%d cell=(%d,%d) action=%s",
			m_pInvBox->ID(), item->object_id(), position.x, position.y,
			reposition ? "reposition" : "transfer in");
	if (!reposition)
		move_item_from_to(m_pActorInvOwner->object_id(), m_pInvBox->ID(), item->object_id());
	UpdateDeadBodyBag();
	return true;
}

bool CUIActorMenu::ToDeadBodyBag(CUICellItem* itm, bool b_use_cursor_pos)
{
	if (IsGridBoxOpen())
		return MoveToGridBox(itm, b_use_cursor_pos);

	if (m_pPartnerInvOwner)
	{
		if (!m_pPartnerInvOwner->deadbody_can_take_status())
			return false;
	}
	else if (!m_pInvBox->can_take())
		return false;

	PIItem quest_item = (PIItem)itm->m_pData;
	if (quest_item->IsQuestItem())
		return false;

	CUIDragDropListEx* old_owner = itm->OwnerList();
	CUIDragDropListEx* new_owner = NULL;

	if (b_use_cursor_pos)
	{
		new_owner = CUIDragDropListEx::m_drag_item->BackList();
		VERIFY(new_owner==m_pDeadBodyBagList);
	}
	else
		new_owner = m_pDeadBodyBagList;

	CUICellItem* i = old_owner->RemoveItem(itm, (old_owner == new_owner));

	if (b_use_cursor_pos)
		new_owner->SetItem(i, old_owner->GetDragItemPosition());
	else
		new_owner->SetItem(i);

	PIItem iitem = (PIItem)i->m_pData;

	if (m_pPartnerInvOwner)
	{
		move_item_from_to(m_pActorInvOwner->object_id(), m_pPartnerInvOwner->object_id(), iitem->object_id());
	}
	else // box
	{
		move_item_from_to(m_pActorInvOwner->object_id(), m_pInvBox->ID(), iitem->object_id());
	}

	UpdateDeadBodyBag();
	return true;
}

void CUIActorMenu::UpdateDeadBodyBag()
{
	string64 buf;

	LPCSTR kg_str = CStringTable().translate("st_kg").c_str();
	float total = 0.f;

	if (IsGridBoxOpen() || xr_strcmp(m_sort_kinds[current_sort_mode()], "s_all"))
	{
		TIItemContainer items_list;

		if (m_pPartnerInvOwner)
			m_pPartnerInvOwner->inventory().AddAvailableItems(items_list, false, m_pPartnerInvOwner->is_alive());
		else
			m_pInvBox->AddAvailableItems(items_list);

		if (!items_list.empty())
		{
			TIItemContainer::iterator it = items_list.begin();
			TIItemContainer::iterator it_e = items_list.end();

			for (; it != it_e; it++)
			{
				PIItem itm = *it;
				total += itm->Weight();
			}
		}
	}
	else
		total = CalcItemsWeight(m_pDeadBodyBagList);

	xr_sprintf(buf, "%.1f %s", total, kg_str);
	m_PartnerWeight->SetText(buf);
	m_PartnerWeight->AdjustWidthToText();

	Fvector2 pos = m_PartnerWeight->GetWndPos();
	pos.x = m_PartnerWeight_end_x - m_PartnerWeight->GetWndSize().x - 5.0f;
	m_PartnerWeight->SetWndPos(pos);
	pos.x = pos.x - m_PartnerBottomInfo->GetWndSize().x - 5.0f;
	m_PartnerBottomInfo->SetWndPos(pos);
}

void CUIActorMenu::TakeAllFromPartner(CUIWindow* w, void* d)
{
	VERIFY(m_pActorInvOwner);
	if (!m_pPartnerInvOwner)
	{
		if (m_pInvBox)
		{
			TakeAllFromInventoryBox();
		}
		return;
	}

	u32 const cnt = m_pDeadBodyBagList->ItemsCount();
	for (u32 i = 0; i < cnt; ++i)
	{
		CUICellItem* ci = m_pDeadBodyBagList->GetItemIdx(i);
		for (u32 j = 0; j < ci->ChildsCount(); ++j)
		{
			PIItem j_item = (PIItem)(ci->Child(j)->m_pData);
			move_item_check(j_item, m_pPartnerInvOwner, m_pActorInvOwner, false);
		}
		PIItem item = (PIItem)(ci->m_pData);
		move_item_check(item, m_pPartnerInvOwner, m_pActorInvOwner, false);
	}

	m_pDeadBodyBagList->ClearAll(true);
}

void CUIActorMenu::TakeAllFromInventoryBox()
{
	u16 actor_id = m_pActorInvOwner->object_id();
	if (IsGridBoxOpen())
	{
		TIItemContainer items;
		m_pInvBox->AddAvailableItems(items);
		for (auto* item : items)
			move_item_from_to(m_pInvBox->ID(), actor_id, item->object_id());
		m_pDeadBodyBagList->ClearAll(true);
		UpdateDeadBodyBag();
		return;
	}

	u32 const cnt = m_pDeadBodyBagList->ItemsCount();
	for (u32 i = 0; i < cnt; ++i)
	{
		CUICellItem* ci = m_pDeadBodyBagList->GetItemIdx(i);
		for (u32 j = 0; j < ci->ChildsCount(); ++j)
		{
			PIItem j_item = (PIItem)(ci->Child(j)->m_pData);
			move_item_from_to(m_pInvBox->ID(), actor_id, j_item->object_id());
		}

		PIItem item = (PIItem)(ci->m_pData);
		move_item_from_to(m_pInvBox->ID(), actor_id, item->object_id());
	}

	m_pDeadBodyBagList->ClearAll(true);
}

void CUIActorMenu::PutAllToPartner(CUIWindow* w, void* d)
{
	VERIFY(m_pActorInvOwner);
	if (!m_pPartnerInvOwner)
	{
		if (m_pInvBox)
		{
			PutAllToInventoryBox();
		}
		return;
	}

	u32 const cnt = m_pInventoryBagList->ItemsCount();
	for (u32 i = 0; i < cnt; ++i)
	{
		CUICellItem* ci = m_pInventoryBagList->GetItemIdx(i);
		for (u32 j = 0; j < ci->ChildsCount(); ++j)
		{
			PIItem j_item = (PIItem)(ci->Child(j)->m_pData);
			if (j_item->IsQuestItem()) continue;
			move_item_check(j_item, m_pActorInvOwner, m_pPartnerInvOwner, false);
		}
		PIItem item = (PIItem)(ci->m_pData);
		if (item->IsQuestItem()) continue;
		move_item_check(item, m_pActorInvOwner, m_pPartnerInvOwner, false);
	}

	FilterActorBagList(current_sort_mode());
}

void CUIActorMenu::PutAllToInventoryBox()
{
	u16 actor_id = m_pActorInvOwner->object_id();
	if (IsGridBoxOpen() && !m_pInvBox->can_take())
		return;

	u32 const cnt = m_pInventoryBagList->ItemsCount();
	for (u32 i = 0; i < cnt; ++i)
	{
		CUICellItem* ci = m_pInventoryBagList->GetItemIdx(i);
		for (u32 j = 0; j < ci->ChildsCount(); ++j)
		{
			PIItem j_item = (PIItem)(ci->Child(j)->m_pData);
			if (j_item->IsQuestItem()) continue;
			Ivector2 position;
			if (IsGridBoxOpen() && !m_pInvBox->PlaceGridItem(j_item, position, false))
				continue;
			move_item_from_to(actor_id, m_pInvBox->ID(), j_item->object_id());
		}

		PIItem item = (PIItem)(ci->m_pData);
		if (item->IsQuestItem()) continue;
		Ivector2 position;
		if (IsGridBoxOpen() && !m_pInvBox->PlaceGridItem(item, position, false))
			continue;
		move_item_from_to(actor_id, m_pInvBox->ID(), item->object_id());
	}

	FilterActorBagList(current_sort_mode());
}
