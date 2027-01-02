#include "TutorialGame.h"
#include "GameWorld.h"
#include "Debug.h"

#include "./Physics/PhysicsObject.h"
#include "./Physics/PositionConstraint.h"
#include "./Physics/OrientationConstraint.h"

#include "RenderObject.h"
#include "GLTFRenderObject.h"
#include "StateGameObject.h"
#include "Window.h"

using namespace NCL;
using namespace CSC8503;

TutorialGame::TutorialGame(GameWorld& inWorld, GameTechRendererInterface& inRenderer, PhysicsSystem& inPhysics, Controller& inController)
	: world(inWorld),
	renderer(inRenderer),
	physics(inPhysics),
	controller(inController)
{
	forceMagnitude = 10.0f;
	useGravity = true;
	inPhysics.UseGravity(useGravity);
	inSelectionMode = false;
	freeCamera = false;

	score = 0;

	controller.MapAxis(3, "XLook");
	controller.MapAxis(4, "YLook");
	controller.MapAxis(2, "Forward");
	controller.MapAxis(0, "Sidestep");
	controller.MapAxis(1, "UpDown");
	world.GetMainCamera().SetController(controller);

	world.SetSunPosition({ -200.0f, 60.0f, -200.0f });
	world.SetSunColour({ 0.8f, 0.8f, 0.5f });

	cubeMesh = renderer.LoadMesh("cube.msh");
	sphereMesh = renderer.LoadMesh("sphere.msh");
	capsuleMesh = renderer.LoadMesh("capsule.msh");

	defaultTex = renderer.LoadTexture("Default.png");
	checkerTex = renderer.LoadTexture("checkerboard.png");
	glassTex = renderer.LoadTexture("stainedglass.png");

	renderer.LoadGLTF("Level.gltf", level);

	renderer.LoadGLTF("CesiumMan/CesiumMan.glTF", playerChar);
	renderer.LoadGLTF("CesiumMilkTruck/v2.glTF", playerVehicle);
	//const Matrix4 vehicleAxisCorrection = Matrix::Rotation(180.0f, Vector3(0, 1, 0));
	//for (auto& node : playerVehicle.sceneNodes) {
	//	node.worldMatrix = vehicleAxisCorrection * node.worldMatrix;
	//}

	renderer.LoadGLTF("car/sportcar.017.gltf", enemyVehicle);
	enemyMesh = renderer.LoadMesh("Role_T.msh");
	enemyAnim = new MeshAnimation("Role_T.anm");


	renderer.LoadGLTF("car/sportcar.017.gltf", enemyVehicle);

	checkerMaterial.type = MaterialType::Opaque;
	checkerMaterial.diffuseTex = checkerTex;

	glassMaterial.type = MaterialType::Transparent;
	glassMaterial.diffuseTex = glassTex;

	enemyMaterial.type = MaterialType::Opaque;
	//enemyMaterial.diffuseTex	= glassTex;

	enemyMaterial.meshLayers.push_back(
		{
			.type = MaterialType::Opaque,
			.diffuseTex = renderer.LoadTexture("/RealisticCharacter/role/hair.tga"),
		}
		);
	enemyMaterial.meshLayers.push_back(
		{
			.type = MaterialType::Opaque,
			.diffuseTex = renderer.LoadTexture("/RealisticCharacter/role/head.tga"),
		}
		);

	enemyMaterial.meshLayers.push_back(
		{
			.type = MaterialType::Opaque,
			.diffuseTex = renderer.LoadTexture("/RealisticCharacter/role/Body.tga"),
		}
		);

	enemyMaterial.meshLayers.push_back(
		{
			.type = MaterialType::Opaque,
			.diffuseTex = renderer.LoadTexture("/RealisticCharacter/weapon/weapon.tga"),
		}
		);

	InitCamera();
	InitWorld();
}

/*

Each of the little demo scenarios used in the game uses the same 2 meshes,
and the same texture and shader. There's no need to ever load in anything else
for this module, even in the coursework, but you can add it if you like!

*/
TutorialGame::~TutorialGame() {
	delete cubeMesh;
	delete sphereMesh;

	delete enemyMesh;
}

void TutorialGame::UpdateGame(float dt) {
	if (freeCamera && !inSelectionMode) {
		world.GetMainCamera().UpdateCamera(dt);
	}
	if (lockedObject != nullptr && !freeCamera) {
		Vector3 objPos = lockedObject->GetTransform().GetPosition();
		Vector3 camPos = objPos + lockedObject->GetTransform().GetOrientation() * lockedOffset;

		Matrix4 temp = Matrix::View(camPos, objPos, Vector3(0, 1, 0));

		Matrix4 modelMat = Matrix::Inverse(temp);

		Quaternion q(modelMat);
		Vector3 angles = q.ToEuler(); //nearly there now!

		world.GetMainCamera().SetPosition(camPos);
		world.GetMainCamera().SetPitch(angles.x);
		world.GetMainCamera().SetYaw(angles.y);
	}

	if (playerVehicleObject && !freeCamera) {
		PhysicsObject* playerPhysics = playerVehicleObject->GetPhysicsObject();
		Vector3 forward = playerVehicleObject->GetTransform().GetOrientation() * Vector3(0, 0, -100);
		if ((Window::GetKeyboard()->KeyDown(KeyCodes::W) || Window::GetKeyboard()->KeyDown(KeyCodes::UP)) && Vector::Dot(playerPhysics->GetLinearVelocity(), forward) < 4000) {
			playerPhysics->AddForce(forward);
		}
		if ((Window::GetKeyboard()->KeyDown(KeyCodes::S) || Window::GetKeyboard()->KeyDown(KeyCodes::DOWN)) && Vector::Dot(playerPhysics->GetLinearVelocity(), forward) > -800) {
			playerPhysics->AddForce(-forward * 0.5f);
		}
		if ((Window::GetKeyboard()->KeyDown(KeyCodes::A) || Window::GetKeyboard()->KeyDown(KeyCodes::LEFT)) && playerPhysics->GetAngularVelocity().y < 5) {
			playerPhysics->AddTorque(Vector3(0, 6.5, 0));
		}
		if ((Window::GetKeyboard()->KeyDown(KeyCodes::D) || Window::GetKeyboard()->KeyDown(KeyCodes::RIGHT)) && playerPhysics->GetAngularVelocity().y > -5) {
			playerPhysics->AddTorque(Vector3(0, -6.5, 0));
		}
		if (Window::GetKeyboard()->KeyPressed(KeyCodes::SPACE)) {
			//TODO: check if touching ground
			//playerPhysics->AddForce(Vector3(0, 1000, 0));
		}
	}

	UpdateKeys();

	//if (useGravity) {
	//	Debug::Print("(G)ravity on", Vector2(5, 95), Debug::RED);
	//}
	//else {
	//	Debug::Print("(G)ravity off", Vector2(5, 95), Debug::RED);
	//}

	RayCollision closestCollision;

	if (Window::GetKeyboard()->KeyPressed(NCL::KeyCodes::K) && selectionObject) {
		Vector3 rayPos;
		Vector3 rayDir;

		rayDir = selectionObject->GetTransform().GetOrientation() * Vector3(0, 0, -1);

		rayPos = selectionObject->GetTransform().GetPosition();

		Ray r = Ray(rayPos, rayDir);

		if (world.Raycast(r, closestCollision, true, selectionObject)) {
			if (objClosest) {
				objClosest->GetRenderObject()->SetColour(Vector4(1, 1, 1, 1));
			}
			objClosest = (GameObject*)closestCollision.node;

			objClosest->GetRenderObject()->SetColour(Vector4(1, 0, 1, 1));
		}
	}

	if (testStateObject != nullptr) {
		testStateObject->Update(dt);
	}

	Debug::Print("Score: " + std::to_string(score), Vector2(5, 95));

	//Debug::DrawLine(Vector3(), Vector3(100, 0, 0), Vector4(1, 0, 0, 1));
	//Debug::DrawLine(Vector3(), Vector3(0, 100, 0), Vector4(0, 1, 0, 1));
	//Debug::DrawLine(Vector3(), Vector3(0, 0, 100), Vector4(0, 0, 1, 1));

	//SelectObject();
	//MoveSelectedObject();
}
/*
This is called after the game + physics have ran, but BEFORE rendering occurs

Should remove the appearance of jerky movement when the camera is locked to a character.

Should? As if I've actually tested this.
*/
void TutorialGame::PostPhysicsUpdate() {
	if (lockedObject != nullptr && !freeCamera) {
		Vector3 objPos = lockedObject->GetTransform().GetPosition() + Vector3(0, 1.2f, 0);
		Vector3 camPos = objPos + lockedObject->GetTransform().GetOrientation() * lockedOffset;

		Matrix4 temp = Matrix::View(camPos, objPos, Vector3(0, 1, 0));

		Matrix4 modelMat = Matrix::Inverse(temp);

		Quaternion q(modelMat);
		Vector3 angles = q.ToEuler(); //nearly there now!

		world.GetMainCamera().SetPosition(camPos);
		world.GetMainCamera().SetPitch(angles.x);
		world.GetMainCamera().SetYaw(angles.y);
	}
}

void TutorialGame::UpdateKeys() {
	if (Window::GetKeyboard()->KeyPressed(KeyCodes::C)) {
		freeCamera = !freeCamera;
	}

	if (Window::GetKeyboard()->KeyPressed(KeyCodes::F1)) {
		InitWorld(); //We can reset the simulation at any time with F1
		selectionObject = nullptr;
	}

	//if (Window::GetKeyboard()->KeyPressed(KeyCodes::F2)) {
	//	InitCamera(); //F2 will reset the camera to a specific default place
	//}

	//if (Window::GetKeyboard()->KeyPressed(KeyCodes::G)) {
	//	useGravity = !useGravity; //Toggle gravity!
	//	physics.UseGravity(useGravity);
	//}
	//Running certain physics updates in a consistent order might cause some
	//bias in the calculations - the same objects might keep 'winning' the constraint
	//allowing the other one to stretch too much etc. Shuffling the order so that it
	//is random every frame can help reduce such bias.
	if (Window::GetKeyboard()->KeyPressed(KeyCodes::F9)) {
		world.ShuffleConstraints(true);
	}
	if (Window::GetKeyboard()->KeyPressed(KeyCodes::F10)) {
		world.ShuffleConstraints(false);
	}

	if (Window::GetKeyboard()->KeyPressed(KeyCodes::F7)) {
		world.ShuffleObjects(true);
	}
	if (Window::GetKeyboard()->KeyPressed(KeyCodes::F8)) {
		world.ShuffleObjects(false);
	}

	//if (lockedObject) {
	//	LockedObjectMovement();
	//}
	//else {
	//	DebugObjectMovement();
	//}
}

void TutorialGame::LockedObjectMovement() {
	Matrix4 view = world.GetMainCamera().BuildViewMatrix();
	Matrix4 camWorld = Matrix::Inverse(view);

	Vector3 rightAxis = Vector3(camWorld.GetColumn(0)); //view is inverse of model!

	//forward is more tricky -  camera forward is 'into' the screen...
	//so we can take a guess, and use the cross of straight up, and
	//the right axis, to hopefully get a vector that's good enough!

	Vector3 fwdAxis = Vector::Cross(Vector3(0, 1, 0), rightAxis);
	fwdAxis.y = 0.0f;
	fwdAxis = Vector::Normalise(fwdAxis);

	if (Window::GetKeyboard()->KeyDown(KeyCodes::UP)) {
		selectionObject->GetPhysicsObject()->AddForce(fwdAxis);
	}

	if (Window::GetKeyboard()->KeyDown(KeyCodes::DOWN)) {
		selectionObject->GetPhysicsObject()->AddForce(-fwdAxis);
	}

	if (Window::GetKeyboard()->KeyDown(KeyCodes::NEXT)) {
		selectionObject->GetPhysicsObject()->AddForce(Vector3(0, -10, 0));
	}
}

void TutorialGame::DebugObjectMovement() {
	//If we've selected an object, we can manipulate it with some key presses
	if (inSelectionMode && selectionObject) {
		//Twist the selected object!
		if (Window::GetKeyboard()->KeyDown(KeyCodes::LEFT)) {
			selectionObject->GetPhysicsObject()->AddTorque(Vector3(-10, 0, 0));
		}

		if (Window::GetKeyboard()->KeyDown(KeyCodes::RIGHT)) {
			selectionObject->GetPhysicsObject()->AddTorque(Vector3(10, 0, 0));
		}

		if (Window::GetKeyboard()->KeyDown(KeyCodes::NUM7)) {
			selectionObject->GetPhysicsObject()->AddTorque(Vector3(0, 10, 0));
		}

		if (Window::GetKeyboard()->KeyDown(KeyCodes::NUM8)) {
			selectionObject->GetPhysicsObject()->AddTorque(Vector3(0, -10, 0));
		}

		if (Window::GetKeyboard()->KeyDown(KeyCodes::RIGHT)) {
			selectionObject->GetPhysicsObject()->AddTorque(Vector3(10, 0, 0));
		}

		if (Window::GetKeyboard()->KeyDown(KeyCodes::UP)) {
			selectionObject->GetPhysicsObject()->AddForce(Vector3(0, 0, -10));
		}

		if (Window::GetKeyboard()->KeyDown(KeyCodes::DOWN)) {
			selectionObject->GetPhysicsObject()->AddForce(Vector3(0, 0, 10));
		}

		if (Window::GetKeyboard()->KeyDown(KeyCodes::NUM5)) {
			selectionObject->GetPhysicsObject()->AddForce(Vector3(0, -10, 0));
		}
	}
}

void TutorialGame::InitCamera() {
	world.GetMainCamera().SetNearPlane(0.1f);
	world.GetMainCamera().SetFarPlane(500.0f);
	world.GetMainCamera().SetPitch(-15.0f);
	world.GetMainCamera().SetYaw(315.0f);
	world.GetMainCamera().SetPosition(Vector3(-60, 40, 60));
	lockedObject = playerVehicleObject;
}

void TutorialGame::InitWorld() {
	world.ClearAndErase();
	physics.Clear();

	//InitMixedGridWorld(10, 10, 3.5f, 3.5f);

	//testStateObject = AddStateObjectToWorld(Vector3(0, 10, 0));
	testStateObject = nullptr;

	//InitMixedGridWorld(10, 10, 5, 5);
	//InitDefaultFloor();

	InitLevel();

	InitGameExamples();
}

void TutorialGame::InitLevel() {
	GameObject* levelObject = new GameObject("Level");
	levelObject->GetTransform().SetPosition(Vector3());
	levelObject->SetRenderObject(new GLTFRenderObject(levelObject->GetTransform(), level));
	AABBVolume* volume = new AABBVolume(Vector3(0, 0, 0));
	levelObject->SetBoundingVolume(volume);
	PhysicsObject* levelPhysics = new PhysicsObject(levelObject->GetTransform(), volume);
	levelPhysics->SetInverseMass(0);
	levelObject->SetPhysicsObject(levelPhysics);
	world.AddGameObject(levelObject);

	// this kind of matches the blender geo nodes setup, not like I intend to change it anyway
	const int gridSize = 6;
	const float groundSize = 160.0f;
	const float buildingSpacing = groundSize / (gridSize + 1);
	const float buildingWidth = buildingSpacing * 0.5f;
	const float buildingHeight = 50.0f;

	// floor
	AddEmptyCollider(Vector3(0, -1, 0), Vector3(groundSize, 2, groundSize));

	// walls
	for (int i = 0; i < 4; i++) {
		Matrix3 rot = Quaternion::RotationMatrix<Matrix3>(Quaternion::AxisAngleToQuaterion(Vector3(0, 1, 0), 90 * i));
		AddEmptyCollider(rot * Vector3(0, 50, groundSize / 2 + 1), Vector3(i % 2 == 0 ? groundSize : 2, 100, i % 2 == 0 ? 2: groundSize));
	}

	// buildings
	const float baseOffset = buildingSpacing * (gridSize - 1) / 2;
	for (int i = 0; i < gridSize; i++) {
		for (int j = 0; j < gridSize; j++) {
			AddEmptyCollider(Vector3(i * buildingSpacing - baseOffset, buildingHeight / 2, j * buildingSpacing - baseOffset), Vector3(buildingWidth, buildingHeight, buildingWidth));
		}
	}
}

GameObject* TutorialGame::AddEmptyCollider(const Vector3& position, Vector3 dimensions, float inverseMass) {
	GameObject* o = new GameObject("Object");
	o->GetTransform().SetPosition(position);
	AABBVolume* vol = new AABBVolume(dimensions * 0.5f);
	o->SetBoundingVolume(vol);
	PhysicsObject* phys = new PhysicsObject(o->GetTransform(), vol);
	phys->SetInverseMass(inverseMass);
	o->SetPhysicsObject(phys);
	world.AddGameObject(o);
	return o;
}

/*

A single function to add a large immoveable cube to the bottom of our world

*/
GameObject* TutorialGame::AddFloorToWorld(const Vector3& position) {
	GameObject* floor = new GameObject();

	Vector3 floorSize = Vector3(200, 2, 200);
	AABBVolume* volume = new AABBVolume(floorSize);
	floor->SetBoundingVolume(volume);
	floor->GetTransform()
		.SetScale(floorSize * 2.0f)
		.SetPosition(position);

	floor->SetRenderObject(new RenderObject(floor->GetTransform(), cubeMesh, checkerMaterial));
	floor->SetPhysicsObject(new PhysicsObject(floor->GetTransform(), floor->GetBoundingVolume()));

	floor->GetPhysicsObject()->SetInverseMass(0);
	floor->GetPhysicsObject()->InitCubeInertia();

	world.AddGameObject(floor);

	return floor;
}

/*

Builds a game object that uses a sphere mesh for its graphics, and a bounding sphere for its
rigid body representation. This and the cube function will let you build a lot of 'simple'
physics worlds. You'll probably need another function for the creation of OBB cubes too.

*/
GameObject* TutorialGame::AddSphereToWorld(const Vector3& position, float radius, float inverseMass) {
	GameObject* sphere = new GameObject();

	Vector3 sphereSize = Vector3(radius, radius, radius);
	SphereVolume* volume = new SphereVolume(radius);
	sphere->SetBoundingVolume(volume);

	sphere->GetTransform()
		.SetScale(sphereSize)
		.SetPosition(position);

	sphere->SetRenderObject(new RenderObject(sphere->GetTransform(), sphereMesh, glassMaterial));
	sphere->SetPhysicsObject(new PhysicsObject(sphere->GetTransform(), sphere->GetBoundingVolume()));

	sphere->GetPhysicsObject()->SetInverseMass(inverseMass);
	sphere->GetPhysicsObject()->InitSphereInertia();

	world.AddGameObject(sphere);

	return sphere;
}

GameObject* TutorialGame::AddCubeToWorld(const Vector3& position, Vector3 dimensions, float inverseMass) {
	GameObject* cube = new GameObject();

	AABBVolume* volume = new AABBVolume(dimensions * 0.5f);
	cube->SetBoundingVolume(volume);

	cube->GetTransform()
		.SetPosition(position)
		.SetScale(dimensions);

	cube->SetRenderObject(new RenderObject(cube->GetTransform(), cubeMesh, checkerMaterial));
	cube->SetPhysicsObject(new PhysicsObject(cube->GetTransform(), cube->GetBoundingVolume()));

	cube->GetPhysicsObject()->SetInverseMass(inverseMass);
	cube->GetPhysicsObject()->InitCubeInertia();

	world.AddGameObject(cube);

	return cube;
}

GameObject* TutorialGame::AddPlayerToWorld(const Vector3& position) {
	float meshSize = 2.5f;
	float inverseMass = 0.5f;

	GameObject* character = new GameObject();

	AABBVolume* volume = new AABBVolume(Vector3(0.3f, 0.9f, 0.3f) * meshSize);
	character->SetBoundingVolume(volume);

	character->GetTransform()
		.SetScale(Vector3(meshSize, meshSize, meshSize))
		.SetPosition(position);

	character->SetRenderObject(new GLTFRenderObject(character->GetTransform(), playerChar));

	character->SetPhysicsObject(new PhysicsObject(character->GetTransform(), character->GetBoundingVolume()));

	character->GetRenderObject()->SetAnimation(*playerChar.animations[0]);

	character->GetPhysicsObject()->SetInverseMass(inverseMass);
	character->GetPhysicsObject()->InitSphereInertia();

	world.AddGameObject(character);

	return character;
}

GameObject* TutorialGame::AddPlayerVehicleToWorld(const Vector3& position) {
	float meshSize = 1.0f;
	float inverseMass = 0.5f;

	GameObject* player = new GameObject();
	//OBBVolume* volume = new OBBVolume(Vector3(1.13f, 1.29f, 2.435f));
	SphereVolume* volume = new SphereVolume(1.29f);

	player->SetBoundingVolume(volume);

	player->GetTransform()
		.SetScale(Vector3(meshSize, meshSize, meshSize))
		.SetPosition(position);

	player->SetRenderObject(new GLTFRenderObject(player->GetTransform(), playerVehicle));

	player->SetPhysicsObject(new PhysicsObject(player->GetTransform(), player->GetBoundingVolume()));

	player->GetPhysicsObject()->SetInverseMass(inverseMass);
	player->GetPhysicsObject()->InitCubeInertia();

	world.AddGameObject(player);

	return player;
}

GameObject* TutorialGame::AddEnemyToWorld(const Vector3& position) {
	float meshSize = 1.0f;
	float inverseMass = 0.5f;

	GameObject* character = new GameObject();
	SphereVolume* volume = new SphereVolume(1.0f);

	character->SetBoundingVolume(volume);

	character->GetTransform()
		.SetScale(Vector3(meshSize, meshSize, meshSize))
		.SetPosition(position);

	character->SetRenderObject(new RenderObject(character->GetTransform(), enemyMesh, enemyMaterial));

	character->SetPhysicsObject(new PhysicsObject(character->GetTransform(), character->GetBoundingVolume()));

	character->GetPhysicsObject()->SetInverseMass(inverseMass);
	character->GetPhysicsObject()->InitSphereInertia();

	character->GetRenderObject()->SetAnimation(*enemyAnim);

	world.AddGameObject(character);

	return character;
}


GameObject* TutorialGame::AddEnemyVehicleToWorld(const Vector3& position) {
	float meshSize = 0.025f;
	float inverseMass = 0.5f;

	GameObject* character = new GameObject();

	AABBVolume* volume = new AABBVolume(Vector3(0.3f, 0.9f, 0.3f) * meshSize);
	character->SetBoundingVolume(volume);

	character->GetTransform()
		.SetScale(Vector3(meshSize, meshSize, meshSize))
		.SetPosition(position);

	character->SetRenderObject(new GLTFRenderObject(character->GetTransform(), enemyVehicle));

	character->SetPhysicsObject(new PhysicsObject(character->GetTransform(), character->GetBoundingVolume()));

	character->GetPhysicsObject()->SetInverseMass(inverseMass);
	character->GetPhysicsObject()->InitSphereInertia();

	world.AddGameObject(character);

	return character;
}

StateGameObject* TutorialGame::AddStateObjectToWorld(const Vector3& position) {
	float meshSize = 2.0f;
	float inverseMass = 0.5f;

	StateGameObject* stateObj = new StateGameObject();

	AABBVolume* volume = new AABBVolume(Vector3(0.3f, 0.9f, 0.3f) * meshSize);
	stateObj->SetBoundingVolume(volume);

	stateObj->GetTransform()
		.SetScale(Vector3(meshSize, meshSize, meshSize))
		.SetPosition(position);

	stateObj->SetRenderObject(new RenderObject(stateObj->GetTransform(), cubeMesh, checkerMaterial));

	stateObj->SetPhysicsObject(new PhysicsObject(stateObj->GetTransform(), stateObj->GetBoundingVolume()));

	stateObj->GetPhysicsObject()->SetInverseMass(inverseMass);
	stateObj->GetPhysicsObject()->InitSphereInertia();

	world.AddGameObject(stateObj);

	return stateObj;
}

void TutorialGame::InitDefaultFloor() {
	AddFloorToWorld(Vector3(0, -1, 0));
}

void TutorialGame::InitGameExamples() {
	//AddPlayerToWorld(Vector3(0, 5, 0));
	playerVehicleObject = AddPlayerVehicleToWorld(Vector3(15, 5, 0));
	LockCameraToObject(playerVehicleObject);

	//AddEnemyToWorld(Vector3(30, 5, 0));
	AddEnemyVehicleToWorld(Vector3(45, 5, 0));
}

void TutorialGame::InitSphereGridWorld(int numRows, int numCols, float rowSpacing, float colSpacing, float radius) {
	for (int x = 0; x < numCols; ++x) {
		for (int z = 0; z < numRows; ++z) {
			Vector3 position = Vector3(x * colSpacing, 10.0f, z * rowSpacing);
			AddSphereToWorld(position, radius, 1.0f);
		}
	}
	AddFloorToWorld(Vector3(0, -2, 0));
}

void TutorialGame::InitMixedGridWorld(int numRows, int numCols, float rowSpacing, float colSpacing) {
	float sphereRadius = 1.0f;
	Vector3 cubeDims = Vector3(1, 1, 1);

	for (int x = 0; x < numCols; ++x) {
		for (int z = 0; z < numRows; ++z) {
			Vector3 position = Vector3(x * colSpacing, 10.0f, z * rowSpacing);

			if (rand() % 2) {
				AddCubeToWorld(position, cubeDims);
			}
			else {
				AddSphereToWorld(position, sphereRadius);
			}
		}
	}
}

void TutorialGame::ObjectTest() {
	float sphereRadius = 1.0f;
	Vector3 cubeDims = Vector3(1, 1, 1);

	int objectCount = 40;

	Vector3 position;

	GameObject* q = AddCubeToWorld(position, cubeDims);
	q->GetRenderObject()->SetColour(Vector4(1, 0, 1, 1));
	position.x += 6;

	for (int x = 0; x < objectCount; ++x) {
		GameObject* a;

		if (x / 10 & 1) {
			a = AddCubeToWorld(position, cubeDims);
		}
		else {
			a = AddSphereToWorld(position, sphereRadius);
		}

		//if (x & 1) {
		//	a = AddCubeToWorld(position, cubeDims);
		//}
		//else {
		//	a = AddSphereToWorld(position, sphereRadius);
		//}

		//GameObject* a = AddCubeToWorld(position, cubeDims);

		if (x % 3 == 0) {
			a->GetRenderObject()->SetColour(Vector4(1, 0, 0, 1));
		}
		else if (x % 3 == 1) {
			a->GetRenderObject()->SetColour(Vector4(0, 1, 0, 1));
		}
		else if (x % 3 == 2) {
			a->GetRenderObject()->SetColour(Vector4(0, 0, 1, 1));
		}

		position.x += 6;
	}
	//AddSphereToWorld(position, sphereRadius);
	AddCubeToWorld(position, cubeDims);
}

void TutorialGame::InitCubeGridWorld(int numRows, int numCols, float rowSpacing, float colSpacing, const Vector3& cubeDims) {
	for (int x = 1; x < numCols + 1; ++x) {
		for (int z = 1; z < numRows + 1; ++z) {
			Vector3 position = Vector3(x * colSpacing, 10.0f, z * rowSpacing);
			AddCubeToWorld(position, cubeDims, 1.0f);
		}
	}
}

/*
Every frame, this code will let you perform a raycast, to see if there's an object
underneath the cursor, and if so 'select it' into a pointer, so that it can be
manipulated later. Pressing Q will let you toggle between this behaviour and instead
letting you move the camera around.

*/
bool TutorialGame::SelectObject() {
	if (Window::GetKeyboard()->KeyPressed(NCL::KeyCodes::Q)) {
		inSelectionMode = !inSelectionMode;
		if (inSelectionMode) {
			Window::GetWindow()->ShowOSPointer(true);
			Window::GetWindow()->LockMouseToWindow(false);
		}
		else {
			Window::GetWindow()->ShowOSPointer(false);
			Window::GetWindow()->LockMouseToWindow(true);
		}
	}
	if (inSelectionMode) {
		Debug::Print("Press Q to change to camera mode!", Vector2(5, 85));

		if (Window::GetMouse()->ButtonDown(NCL::MouseButtons::Left)) {
			if (selectionObject) {	//set colour to deselected;
				selectionObject->GetRenderObject()->SetColour(Vector4(1, 1, 1, 1));
				selectionObject = nullptr;
			}

			Ray ray = NCL::CollisionDetection::BuildRayFromMouse(world.GetMainCamera());

			RayCollision closestCollision;
			if (world.Raycast(ray, closestCollision, true)) {
				selectionObject = (GameObject*)closestCollision.node;

				selectionObject->GetRenderObject()->SetColour(Vector4(0, 1, 0, 1));
				return true;
			}
			else {
				return false;
			}
		}
		if (Window::GetKeyboard()->KeyPressed(NCL::KeyCodes::L)) {
			if (selectionObject) {
				if (lockedObject == selectionObject) {
					lockedObject = nullptr;
				}
				else {
					lockedObject = selectionObject;
				}
			}
		}
	}
	else {
		Debug::Print("Press Q to change to select mode!", Vector2(5, 85));
	}
	return false;
}

/*
If an object has been clicked, it can be pushed with the right mouse button, by an amount
determined by the scroll wheel. In the first tutorial this won't do anything, as we haven't
added linear motion into our physics system. After the second tutorial, objects will move in a straight
line - after the third, they'll be able to twist under torque aswell.
*/

void TutorialGame::MoveSelectedObject() {
	Debug::Print("Click Force:" + std::to_string(forceMagnitude), Vector2(5, 90));
	forceMagnitude += Window::GetMouse()->GetWheelMovement() * 100.0f;

	if (!selectionObject) {
		return;//we haven't selected anything!
	}
	//Push the selected object!
	if (Window::GetMouse()->ButtonPressed(NCL::MouseButtons::Right)) {
		Ray ray = NCL::CollisionDetection::BuildRayFromMouse(world.GetMainCamera());

		RayCollision closestCollision;
		if (world.Raycast(ray, closestCollision, true)) {
			if (closestCollision.node == selectionObject) {
				selectionObject->GetPhysicsObject()->AddForceAtPosition(
					ray.GetDirection() * forceMagnitude,
					closestCollision.collidedAt);
			}
		}
	}
}

void TutorialGame::BridgeConstraintTest() {
	Vector3 cubeSize = Vector3(8, 8, 8);

	float invCubeMass = 5; // how heavy the middle pieces are
	int numLinks = 10;
	float maxDistance = 30; // constraint distance
	float cubeDistance = 20; // distance between links

	Vector3 startPos = Vector3(500, 500, 500);

	GameObject* start = AddCubeToWorld(startPos + Vector3(0, 0, 0)
		, cubeSize, 0);
	GameObject* end = AddCubeToWorld(startPos + Vector3((numLinks + 2)
		* cubeDistance, 0, 0), cubeSize, 0);

	GameObject* previous = start;

	for (int i = 0; i < numLinks; ++i) {
		GameObject* block = AddCubeToWorld(startPos + Vector3((i + 1) *
			cubeDistance, 0, 0), cubeSize, invCubeMass);
		PositionConstraint* constraint = new PositionConstraint(previous,
			block, maxDistance);
		world.AddConstraint(constraint);
		previous = block;
	}
	PositionConstraint* constraint = new PositionConstraint(previous,
		end, maxDistance);
	world.AddConstraint(constraint);
}