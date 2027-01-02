#pragma once
#include "./Physics/PhysicsSystem.h"
#include "RenderObject.h"
#include "StateGameObject.h"

#include "MeshAnimation.h"
#include "../GLTFLoader/GLTFLoader.h"

#include "GameTechRendererInterface.h"
#include "Controller.h"

namespace NCL {
	namespace CSC8503 {
		class TutorialGame		{
		public:
			TutorialGame(GameWorld& gameWorld, GameTechRendererInterface& renderer, PhysicsSystem& physics, Controller& controller);
			~TutorialGame();

			virtual void UpdateGame(float dt);

			virtual void PostPhysicsUpdate();

		protected:
			void InitCamera();
			void UpdateKeys();

			void InitWorld();

			/*
			These are some of the world/object creation functions I created when testing the functionality
			in the module. Feel free to mess around with them to see different objects being created in different
			test scenarios (constraints, collision types, and so on). 
			*/
			void InitGameExamples();

			void InitSphereGridWorld(int numRows, int numCols, float rowSpacing, float colSpacing, float radius);
			void InitMixedGridWorld(int numRows, int numCols, float rowSpacing, float colSpacing);
			void InitCubeGridWorld(int numRows, int numCols, float rowSpacing, float colSpacing, const Vector3& cubeDims);

			void ObjectTest();

			void InitLevel();

			void InitDefaultFloor();

			bool SelectObject();
			void MoveSelectedObject();
			void DebugObjectMovement();
			void LockedObjectMovement();

			void BridgeConstraintTest();

			GameObject* AddEmptyCollider(const Vector3& position, Vector3 dimensions, float inverseMass = 0.0f);

			GameObject* AddFloorToWorld(const Vector3& position);
			GameObject* AddSphereToWorld(const Vector3& position, float radius, float inverseMass = 10.0f);
			GameObject* AddCubeToWorld(const Vector3& position, Vector3 dimensions, float inverseMass = 10.0f);

			GameObject* AddPlayerToWorld(const Vector3& position);
			GameObject* AddPlayerVehicleToWorld(const Vector3& position);
			
			GameObject* AddEnemyToWorld(const Vector3& position);
			GameObject* AddEnemyVehicleToWorld(const Vector3& position);

			GameWorld&					world;
			GameTechRendererInterface&	renderer;
			PhysicsSystem&				physics;
			Controller&					controller;

			bool useGravity;
			bool inSelectionMode;
			bool freeCamera;

			int score;

			float		forceMagnitude;

			GameObject* selectionObject = nullptr;

			Rendering::Mesh* capsuleMesh	= nullptr;
			Rendering::Mesh* cubeMesh		= nullptr;
			Rendering::Mesh* sphereMesh		= nullptr;

			Rendering::Texture* defaultTex	= nullptr;
			Rendering::Texture* checkerTex	= nullptr;
			Rendering::Texture* glassTex	= nullptr;

			//Coursework Meshes
			Rendering::GLTFScene level;

			Rendering::GLTFScene playerChar;
			Rendering::GLTFScene playerVehicle;
			GameObject* playerVehicleObject;

			Rendering::Mesh* enemyMesh		= nullptr;
			Rendering::GLTFScene enemyVehicle;



			GameTechMaterial checkerMaterial;
			GameTechMaterial glassMaterial;
			GameTechMaterial notexMaterial;
			GameTechMaterial enemyMaterial;

			MeshAnimation* enemyAnim = nullptr;

			//Coursework Additional functionality	
			GameObject* lockedObject	= nullptr;
			Vector3 lockedOffset		= Vector3(0, 4, 14);
			void LockCameraToObject(GameObject* o) {
				lockedObject = o;
			}

			GameObject* objClosest = nullptr;

			StateGameObject* AddStateObjectToWorld(const Vector3& position);
			StateGameObject * testStateObject;
		};
	}
}

