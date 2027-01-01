#pragma once

#include "ContainerItem.h"

class CSE_ALifeDynamicObject;
void SyncTetrisGroundBackpack(CSE_ALifeDynamicObject& entity);

class CBackpack : public CContainerItem
{
private:
	typedef CContainerItem inherited;
public:
	CBackpack();
	virtual ~CBackpack();

	virtual void Load(LPCSTR section);

	virtual void Hit(float P, ALife::EHitType hit_type);

	virtual void OnMoveToSlot(const SInvItemPlace& prev);
	virtual void OnMoveToRuck(const SInvItemPlace& previous_place);
	virtual void OnH_A_Chield();

	float m_additional_weight;
	float m_additional_weight2;
	float m_fPowerRestoreSpeed;
	float m_fPowerLoss;

	virtual BOOL net_Spawn(CSE_Abstract* DC);
	bool IsTetrisBackpack() const;
	void SyncDroppedLocation();
	virtual void net_Export(NET_Packet& P);
	virtual void net_Import(NET_Packet& P);

protected:
	virtual bool install_upgrade_impl(LPCSTR section, bool test);

	bool ContainerContentsEnabled() const override { return IsTetrisBackpack(); }
};
