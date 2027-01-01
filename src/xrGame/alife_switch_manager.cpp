////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_switch_manager.cpp
//	Created 	: 25.12.2002
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife Simulator switch manager
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "../xrCore/perf_slow_event.h"
#include "alife_switch_manager.h"
#include "alife_simulator.h"
#include "xrServer_Objects_ALife.h"
#include "xrServer_Objects_ALife_Items.h"
#include "alife_graph_registry.h"
#include "alife_object_registry.h"
#include "alife_schedule_registry.h"
#include "game_level_cross_table.h"
#include "xrserver.h"
#include "ai_space.h"
#include "level_graph.h"
#include "ActorBackpack.h"

#ifdef DEBUG
#	include "level.h"
#endif // DEBUG

using namespace ALife;

void add_online_impl(CSE_ALifeDynamicObject* object, const bool& update_registries);

struct remove_non_alife_controlled_predicate
{
	xrServer* m_server;

	IC remove_non_alife_controlled_predicate(xrServer* server)
	{
		VERIFY(server);
		m_server = server;
	}

	IC bool operator()(const ALife::_OBJECT_ID& id) const
	{
		CSE_Abstract* object = m_server->game->get_entity_from_eid(id);
		return (!object || !object->m_bALifeControl);
	}
};

namespace
{
struct OwnershipEdge
{
	_OBJECT_ID parent_id;
	_OBJECT_ID child_id;
	bool below_backpack;
};

bool is_backpack(const CSE_Abstract& entity)
{
	return xr_strcmp(entity.s_name.c_str(), "itm_backpack") == 0;
}

// Capture the server projection before Perform_destroy clears the parent links.
xr_vector<OwnershipEdge> capture_backpack_ownership(xrServer& server, const CSE_Abstract& root)
{
	xr_vector<const CSE_Abstract*> parents;
	parents.push_back(&root);
	xr_set<_OBJECT_ID> visited;
	visited.insert(root.ID);
	xr_vector<OwnershipEdge> edges;
	bool contains_backpack = is_backpack(root);
	xr_set<_OBJECT_ID> backpack_tree;
	if (contains_backpack)
		backpack_tree.insert(root.ID);
	unsigned skipped = 0;
	for (size_t i = 0; i < parents.size(); ++i)
	{
		const auto* parent = parents[i];
		for (const auto id : parent->children)
		{
			const auto* child = server.game->get_entity_from_eid(id);
			if (!child || !child->m_bALifeControl || child->ID_Parent != parent->ID ||
				!visited.insert(id).second)
			{
				++skipped;
				continue;
			}

			const bool below_backpack = backpack_tree.find(parent->ID) != backpack_tree.end();
			edges.push_back({parent->ID, id, below_backpack});
			parents.push_back(child);
			const bool backpack = is_backpack(*child);
			contains_backpack |= backpack;
			if (below_backpack || backpack)
				backpack_tree.insert(id);
		}
	}
	if (!contains_backpack)
		edges.clear();
	if (contains_backpack && skipped)
		Msg("! [Tetris inventory] ALife root=%u skipped=%u", root.ID, skipped);
	return edges;
}

void trace_backpack_ownership(const xr_vector<OwnershipEdge>& edges, _OBJECT_ID root, const char* phase)
{
	if (edges.empty())
		return;
	Msg("* [Tetris inventory] ALife %s root=%u edges=%u",
		phase, root, static_cast<unsigned>(edges.size()));
	for (const auto& edge : edges)
		Msg("* [Tetris inventory] ALife %s parent=%u child=%u", phase, edge.parent_id, edge.child_id);
}

void restore_backpack_ownership(CSE_ALifeDynamicObject& root, _OBJECT_ID root_id,
	const xr_vector<OwnershipEdge>& edges)
{
	auto& alife = root.alife();
	xr_map<_OBJECT_ID, CSE_ALifeDynamicObject*> restored;
	restored.emplace(root_id, &root);
	for (const auto& edge : edges)
	{
		auto* child = ai().alife().objects().object(edge.child_id, true);
		if (edge.parent_id == root_id && !is_backpack(root))
		{
			// The stock actor/crate path restores its direct children.
			if (child && child->ID_Parent == root.ID)
				restored.emplace(edge.child_id, child);
			continue;
		}
		if (!edge.below_backpack)
			continue;
		auto* item = smart_cast<CSE_ALifeInventoryItem*>(child);
		if (!item)
			continue;
		child->m_bOnline = false;
		child->ID = alife.server().PerformIDgen(edge.child_id);
		if (!child->can_save())
		{
			alife.release(child);
			continue;
		}

		child->clear_client_data();
		const auto parent = restored.find(edge.parent_id);
		auto* owner = parent != restored.end() ? parent->second : nullptr;
		auto& position_source = owner ? *owner : root;
		child->o_Position = position_source.o_Position;
		child->m_tNodeID = position_source.m_tNodeID;
		child->m_tGraphID = position_source.m_tGraphID;
		alife.graph().add(child, child->m_tGraphID, false);
		if (owner)
			alife.graph().attach(*owner, item, child->m_tGraphID, true);
		else
			alife.scheduled().add(child);
		restored.emplace(edge.child_id, child);
		Msg("* [Tetris inventory] ALife restored old_parent=%u old_child=%u parent=%u child=%u",
			edge.parent_id, edge.child_id, child->ID_Parent, child->ID);
	}
}
}

CALifeSwitchManager::~CALifeSwitchManager()
{
}

void CALifeSwitchManager::add_online(CSE_ALifeDynamicObject* object, bool update_registries)
{
	START_PROFILE("ALife/switch/add_online", PROF_CAT(AI))
		VERIFY((ai().game_graph().vertex(object->m_tGraphID)->level_id() == graph().level().level_id()));

		object->m_bOnline = true;

		NET_Packet tNetPacket;
		CSE_Abstract* l_tpAbstract = smart_cast<CSE_Abstract*>(object);
		server().entity_Destroy(l_tpAbstract);
		object->s_flags.bit_or(M_SPAWN_UPDATE);
		ClientID clientID;
		clientID.set(server().GetServerClient() ? server().GetServerClient()->ID.value() : 0);
		server().Process_spawn(tNetPacket, clientID,FALSE, l_tpAbstract);
		object->s_flags.bit_and(u16(-1) ^ M_SPAWN_UPDATE);

		//Alundaio: Knowing last object to spawn can be very useful to debugging
		if (Core.isDebug())
			Msg("[LSS] Spawning object [%s][%s][%d]", object->name_replace(), *object->s_name, object->ID);

		//Alundaio: Workaround for crash with corpses that end up outside AI map
		//R_ASSERT2(!object->used_ai_locations() || ai().level_graph().valid_vertex_id(object->m_tNodeID), make_string("Invalid vertex for object %s", object->name_replace()));

		object->add_online(update_registries);
		if (is_backpack(*object) && !object->children.empty())
			add_online_impl(object, false);
		if (strstr(Core.Params, "-dbg"))
			trace_backpack_ownership(capture_backpack_ownership(server(), *object), object->ID, "after-online");
	STOP_PROFILE
}

void CALifeSwitchManager::remove_online(CSE_ALifeDynamicObject* object, bool update_registries)
{
	START_PROFILE("ALife/switch/remove_online", PROF_CAT(AI))
		SyncTetrisGroundBackpack(*object);
		const auto original_id = object->ID;
		xr_vector<OwnershipEdge> edges;
		if (strstr(Core.Params, "-dbg"))
		{
			edges = capture_backpack_ownership(server(), *object);
			trace_backpack_ownership(edges, original_id, "before-offline");
		}
		object->m_bOnline = false;

		// Drop client-only children (m_bALifeControl=false, e.g. an online npc's
		// bolt): they aren't in objects(), so add_offline_impl can't handle them.
		m_saved_chidren = object->children;
		m_saved_chidren.erase(
			std::remove_if(
				m_saved_chidren.begin(),
				m_saved_chidren.end(),
				remove_non_alife_controlled_predicate(&server())
			),
			m_saved_chidren.end()
		);

		server().Perform_destroy(object, net_flags(TRUE,TRUE));
		VERIFY(object->children.empty());

		_OBJECT_ID object_id = object->ID;
		object->ID = server().PerformIDgen(object_id);

#ifdef DEBUG
	if (psAI_Flags.test(aiALife))
		Msg						("[LSS] Destroying object [%s][%s][%d]",object->name_replace(),*object->s_name,object->ID);
#endif

		object->add_offline(m_saved_chidren, update_registries);
		if (!edges.empty())
			restore_backpack_ownership(*object, original_id, edges);
	STOP_PROFILE
}

void CALifeSwitchManager::switch_online(CSE_ALifeDynamicObject* object)
{
	START_PROFILE("ALife/switch/switch_online", PROF_CAT(AI))
#ifdef DEBUG
//	if (psAI_Flags.test(aiALife))
		Msg						("[LSS][%d] Going online [%d][%s][%d] ([%f][%f][%f] : [%f][%f][%f]), on '%s'",Device.dwFrame,Device.dwTimeGlobal,object->name_replace(), object->ID,VPUSH(graph().actor()->o_Position),VPUSH(object->o_Position), "*SERVER*");
#endif
		object->switch_online();
	STOP_PROFILE
}

void CALifeSwitchManager::switch_offline(CSE_ALifeDynamicObject* object)
{
	START_PROFILE("ALife/switch/switch_offline", PROF_CAT(AI))
#ifdef DEBUG
//	if (psAI_Flags.test(aiALife))
		Msg							("[LSS][%d] Going offline [%d][%s][%d] ([%f][%f][%f] : [%f][%f][%f]), on '%s'",Device.dwFrame,Device.dwTimeGlobal,object->name_replace(), object->ID,VPUSH(graph().actor()->o_Position),VPUSH(object->o_Position), "*SERVER*");
#endif
		object->switch_offline();
	STOP_PROFILE
}

bool CALifeSwitchManager::synchronize_location(CSE_ALifeDynamicObject* I)
{
	START_PROFILE("ALife/switch/synchronize_location", PROF_CAT(AI))
#ifdef DEBUG
	VERIFY3					(ai().level_graph().level_id() == ai().game_graph().vertex(I->m_tGraphID)->level_id(),*I->s_name,I->name_replace());
	if (!I->children.empty()) {
		u32					size = I->children.size();
		ALife::_OBJECT_ID	*test = (ALife::_OBJECT_ID*)_alloca(size*sizeof(ALife::_OBJECT_ID));
		Memory.mem_copy		(test,&*I->children.begin(),size*sizeof(ALife::_OBJECT_ID));
		std::sort			(test,test + size);
		for (u32 i=1; i<size; ++i) {
			VERIFY3			(test[i - 1] != test[i],"Child is registered twice in the child list",(*I).name_replace());
		}
	}
#endif // DEBUG

		// check if we do not use ai locations
		if (!I->used_ai_locations())
			return (true);

		// check if we are not attached
		if (0xffff != I->ID_Parent)
			return (true);

		// check if we are not online and have an invalid level vertex id
		if (!I->m_bOnline && !ai().level_graph().valid_vertex_id(I->m_tNodeID))
			return (true);

		return ((*I).synchronize_location());
	STOP_PROFILE
}

void CALifeSwitchManager::try_switch_online(CSE_ALifeDynamicObject* I)
{
	START_PROFILE("ALife/switch/try_switch_online", PROF_CAT(AI))
		// so, the object is offline
		// checking if the object is not attached
		if (0xffff != I->ID_Parent)
		{
			// so, object is attached
			// checking if parent is offline too
#ifdef DEBUG
		if (psAI_Flags.test(aiALife)) {
			CSE_ALifeCreatureAbstract	*l_tpALifeCreatureAbstract = smart_cast<CSE_ALifeCreatureAbstract*>(objects().object(I->ID_Parent));
			if (l_tpALifeCreatureAbstract && (l_tpALifeCreatureAbstract->get_health() < EPS_L))
				Msg				("! uncontrolled situation [%d][%d][%s][%f]",I->ID,I->ID_Parent,l_tpALifeCreatureAbstract->name_replace(),l_tpALifeCreatureAbstract->get_health());
			VERIFY2				(!l_tpALifeCreatureAbstract || (l_tpALifeCreatureAbstract->get_health() >= EPS_L),"Parent online, item offline...");
			if (objects().object(I->ID_Parent)->m_bOnline)
				Msg				("! uncontrolled situation [%d][%d][%s][%f]",I->ID,I->ID_Parent,l_tpALifeCreatureAbstract->name_replace(),l_tpALifeCreatureAbstract->get_health());
		}
		VERIFY2					(!objects().object(I->ID_Parent)->m_bOnline,"Parent online, item offline...");
#endif
			return;
		}
#ifdef DEBUG
		VERIFY2(
			(
				ai().game_graph().vertex(I->m_tGraphID)->level_id()
				!=
				ai().level_graph().level_id()
			) ||
			!Level().Objects.net_Find(I->ID) ||
			Level().Objects.dump_all_objects(),
			make_string("frame [%d] time [%d] object [%s] with id [%d] is offline, but is on the level",Device.dwFrame,
				Device.dwTimeGlobal,I->name_replace(),I->ID)
		);
#endif
		I->try_switch_online();

		if (!I->m_bOnline && !I->keep_saved_data_anyway())
			I->clear_client_data();

	STOP_PROFILE
}

void CALifeSwitchManager::try_switch_offline(CSE_ALifeDynamicObject* I)
{
	START_PROFILE("ALife/switch/try_switch_offline", PROF_CAT(AI))
		// checking if the object is not attached
		if (0xffff != I->ID_Parent)
		{
#ifdef DEBUG
		// checking if parent is online too
		CSE_ALifeCreatureAbstract	*l_tpALifeCreatureAbstract = smart_cast<CSE_ALifeCreatureAbstract*>(objects().object(I->ID_Parent));
		if (l_tpALifeCreatureAbstract && (l_tpALifeCreatureAbstract->get_health() < EPS_L))
			Msg				("! uncontrolled situation [%d][%d][%s][%f]",I->ID,I->ID_Parent,l_tpALifeCreatureAbstract->name_replace(),l_tpALifeCreatureAbstract->get_health());

		VERIFY2				(!smart_cast<CSE_ALifeCreatureAbstract*>(objects().object(I->ID_Parent)) || (smart_cast<CSE_ALifeCreatureAbstract*>(objects().object(I->ID_Parent))->get_health() >= EPS_L),"Parent offline, item online...");

		if (!objects().object(I->ID_Parent)->m_bOnline)
			Msg				("! uncontrolled situation [%d][%d][%s][%f]",I->ID,I->ID_Parent,l_tpALifeCreatureAbstract->name_replace(),l_tpALifeCreatureAbstract->get_health());

		VERIFY2				(objects().object(I->ID_Parent)->m_bOnline,"Parent offline, item online...");
#endif
			return;
		}

		I->try_switch_offline();
	STOP_PROFILE
}

void CALifeSwitchManager::switch_object(CSE_ALifeDynamicObject* I)
{
    shared_str perf_name;
    if (perf_capture::enabled()) perf_name = I->s_name;
    // Hold the section name across release(I) paths; never inspect I afterward.
    PERF_SCOPE("alife_object_switch", perf_name.c_str(), I->ID);
	if (I->redundant())
	{
		release(I);
		return;
	}

	if (!synchronize_location(I))
		return;

	if (I->m_bOnline)
		try_switch_offline(I);
	else
		try_switch_online(I);

	if (I->redundant())
		release(I);
}
