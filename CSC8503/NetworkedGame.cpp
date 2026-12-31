#include "NetworkedGame.h"
#include "NetworkPlayer.h"
#include "./Networking/NetworkObject.h"
#include "./Collision/CollisionVolume.h"
#include "./Collision/AABBVolume.h"
#include "./Physics/PhysicsObject.h"
#include "GLTFRenderObject.h"

#include "../NCLCoreClasses/Window.h"

#define COLLISION_MSG 30
#define TEST_MSG 666

using namespace NCL;
using namespace CSC8503;

struct MessagePacket : public GamePacket {
	short playerID = -1;
	short messageID = -1;

	MessagePacket() {
		type = BasicNetworkMessages::Message;
		size = sizeof(short) * 2;
	}
};

NetworkedGame::NetworkedGame(GameWorld& gameWorld, GameTechRendererInterface& renderer, PhysicsSystem& physics, Controller& gameController)
	: TutorialGame(gameWorld, renderer, physics, gameController) {

	timeToNextPacket = 0.0f;
	ackTimer = 0.0f;
	packetsToSnapshot = 0;
	receivedStateID = 0;
	localPlayerID = -1;
	levelStarted = false;
	localPlayer = nullptr;
}

NetworkedGame::~NetworkedGame() {

}

void NetworkedGame::UpdateGame(float dt) {
	timeToNextPacket -= dt;
	if (timeToNextPacket < 0) {

		timeToNextPacket += 1.0f / 20.0f; //20hz server/client update
	}

	if (IsServer()) {
		UpdateAsServer(dt);
	}
	if (IsClient()) {
		UpdateAsClient(dt);
	}

	if (!IsServer() && Window::GetKeyboard()->KeyPressed(KeyCodes::F9)) {
		InitialiseServer(NetworkSystem::GetDefaultPort(), 4);
	}
	if (!IsClient() && Window::GetKeyboard()->KeyPressed(KeyCodes::F10)) {
		InitialiseClient(127, 0, 0, 1, NetworkSystem::GetDefaultPort());
	}

	if (!levelStarted) {
		StartLevel();
	}

	UpdateNetwork();

	TutorialGame::UpdateGame(dt);
}

void NetworkedGame::UpdateAsServer(float dt) {
	UpdateMinimumState();
	packetsToSnapshot--;
	if (packetsToSnapshot < 0) {
		BroadcastSnapshot(false);
		packetsToSnapshot = 5;
	}
	else {
		BroadcastSnapshot(true);
	}

	if (Window::GetKeyboard()->KeyPressed(KeyCodes::B)) {
		MessagePacket newPacket;
		newPacket.messageID = TEST_MSG;
		BroadcastServerPacket(newPacket);
	}
}

void NetworkedGame::UpdateAsClient(float dt) {
	if (Window::GetKeyboard()->KeyPressed(KeyCodes::SPACE)) {
		ClientPacket newPacket;
		newPacket.buttonstates[0] = 1;
		newPacket.lastID = receivedStateID;
		SendClientPacket(newPacket);
	}

	ackTimer -= dt;
	if (ackTimer <= 0.0f) {
		ackTimer = 0.1f;
		ClientPacket ackPacket;
		ackPacket.lastID = receivedStateID;
		SendClientPacket(ackPacket);
	}
}

void NetworkedGame::BroadcastSnapshot(bool deltaFrame) {
	std::vector<GameObject*>::const_iterator first;
	std::vector<GameObject*>::const_iterator last;

	world.GetObjectIterators(first, last);

	for (auto i = first; i != last; ++i) {
		NetworkObject* o = (*i)->GetNetworkObject();
		if (!o) {
			continue;
		}
		int playerState = 0;
		for (const auto& ack : stateIDs) {
			if (ack.second < playerState || playerState == 0) {
				playerState = ack.second;
			}
		}
		GamePacket* newPacket = nullptr;
		if (o->WritePacket(&newPacket, deltaFrame, playerState)) {
			BroadcastServerPacket(*newPacket);
			delete newPacket;
		}
	}
}

void NetworkedGame::UpdateMinimumState() {
	//Periodically remove old data from the server
	int minID = INT_MAX;
	int maxID = 0; //we could use this to see if a player is lagging behind?

	for (auto i : stateIDs) {
		minID = std::min(minID, i.second);
		maxID = std::max(maxID, i.second);
	}
	if (minID == INT_MAX) {
		return;
	}
	//every client has acknowledged reaching at least state minID
	//so we can get rid of any old states!
	std::vector<GameObject*>::const_iterator first;
	std::vector<GameObject*>::const_iterator last;
	world.GetObjectIterators(first, last);

	for (auto i = first; i != last; ++i) {
		NetworkObject* o = (*i)->GetNetworkObject();
		if (!o) {
			continue;
		}
		o->UpdateStateHistory(minID); //clear out old states so they arent taking up memory...
	}
}

NetworkPlayer* NetworkedGame::SpawnPlayer(int playerID) {
	if (playerID < 0) {
		playerID = static_cast<int>(serverPlayers.size());
	}

	for (const auto& entry : serverPlayers) {
		if (entry.first == playerID) {
			return static_cast<NetworkPlayer*>(entry.second);
		}
	}

	const float meshSize = 2.5f;
	NetworkPlayer* player = new NetworkPlayer(this, playerID);
	AABBVolume* volume = new AABBVolume(Vector3(0.3f, 0.9f, 0.3f) * meshSize);
	player->SetBoundingVolume(volume);

	const Vector3 position(0.0f, 10.0f, static_cast<float>(playerID * 5));
	player->GetTransform()
		.SetScale(Vector3(meshSize, meshSize, meshSize))
		.SetPosition(position);
	player->SetRenderObject(new GLTFRenderObject(player->GetTransform(), playerChar));
	player->GetRenderObject()->SetAnimation(*playerChar.animations[0]);
	player->SetPhysicsObject(new PhysicsObject(player->GetTransform(), player->GetBoundingVolume()));
	player->GetPhysicsObject()->SetInverseMass(0.5f);
	player->GetPhysicsObject()->InitSphereInertia();

	world.AddGameObject(player);
	NetworkObject* networkObject = new NetworkObject(*player, player->GetWorldID());
	player->SetNetworkObject(networkObject);
	networkObjects.push_back(networkObject);
	serverPlayers[playerID] = player;
	return player;
}

void NetworkedGame::StartLevel() {
	if (levelStarted || (!IsServer() && !IsClient())) {
		return;
	}
	levelStarted = true;

	std::vector<GameObject*>::const_iterator first;
	std::vector<GameObject*>::const_iterator last;
	world.GetObjectIterators(first, last);
	for (auto i = first; i != last; ++i) {
		if ((*i)->GetNetworkObject()) {
			continue;
		}
		NetworkObject* networkObject = new NetworkObject(**i, (*i)->GetWorldID());
		(*i)->SetNetworkObject(networkObject);
		networkObjects.push_back(networkObject);
	}

	if (IsServer()) {
		localPlayer = SpawnPlayer(0);

		MessagePacket connected;
		connected.type = BasicNetworkMessages::Player_Connected;
		connected.playerID = 0;
		BroadcastServerPacket(connected);
	}
	else if (IsClient()) {
		GamePacket hello(BasicNetworkMessages::Hello);
		hello.size = 0;
		SendClientPacket(hello);
	}
}

void NetworkedGame::ReceivePacketFromClient(GamePacket* payload, int source) {
	if (!payload) {
		return;
	}

	if (payload->type == BasicNetworkMessages::Hello) {
		const int playerID = source + 1;
		SpawnPlayer(playerID);
		stateIDs[source] = 0;

		MessagePacket hello;
		hello.type = BasicNetworkMessages::Hello;
		hello.playerID = playerID;
		hello.messageID = 0;
		SendServerPacket(hello, source);

		MessagePacket connected;
		connected.type = BasicNetworkMessages::Player_Connected;
		connected.playerID = playerID;
		BroadcastServerPacket(connected);
		return;
	}

	if (payload->type == BasicNetworkMessages::Received_State) {
		if (payload->GetTotalSize() >= static_cast<int>(sizeof(ClientPacket))) {
			ClientPacket& clientPacket = static_cast<ClientPacket&>(*payload);
			stateIDs[source] = clientPacket.lastID;
		}
	}
}

void NetworkedGame::ReceivePacketFromServer(GamePacket* payload) {
	if (!payload) {
		return;
	}

	switch (payload->type) {
	case BasicNetworkMessages::Hello: {
		MessagePacket& hello = static_cast<MessagePacket&>(*payload);
		localPlayerID = hello.playerID;
		if (!serverPlayers.count(localPlayerID)) {
			localPlayer = SpawnPlayer(localPlayerID);
		}
		else {
			localPlayer = static_cast<NetworkPlayer*>(serverPlayers[localPlayerID]);
		}
	}break;
	case BasicNetworkMessages::Player_Connected: {
		MessagePacket& connected = static_cast<MessagePacket&>(*payload);
		if (!serverPlayers.count(connected.playerID)) {
			NetworkPlayer* player = SpawnPlayer(connected.playerID);
			if (connected.playerID == localPlayerID) {
				localPlayer = player;
			}
		}
	}break;
	case BasicNetworkMessages::Full_State:
	case BasicNetworkMessages::Delta_State: {
		const int networkID = payload->type == BasicNetworkMessages::Full_State
			? static_cast<FullPacket&>(*payload).objectID
			: static_cast<DeltaPacket&>(*payload).objectID;

		for (NetworkObject* networkObject : networkObjects) {
			if (networkObject->GetNetworkID() == networkID) {
				if (networkObject->ReadPacket(*payload)) {
					receivedStateID = payload->type == BasicNetworkMessages::Full_State
						? static_cast<FullPacket&>(*payload).fullState.stateID
						: static_cast<DeltaPacket&>(*payload).fullID;
				}
				break;
			}
		}
	}break;
	case BasicNetworkMessages::Message: {
		std::cout << "Received message from server!\n";
	}break;
	}
}

void NetworkedGame::OnPlayerCollision(NetworkPlayer* a, NetworkPlayer* b) {
	//detected a collision between players!
	//Only servers should be in control of when this actually has an effect...
	if (IsServer()) {
		MessagePacket newPacket;
		newPacket.messageID = COLLISION_MSG;
		newPacket.playerID = a->GetPlayerNum();
		//newPacket.playerID = b->GetPlayerNum();
		BroadcastServerPacket(newPacket);
	}
}