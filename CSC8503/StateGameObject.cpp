#include "StateGameObject.h"
#include "./AI/StateMachines/StateMachine.h"
#include "./Physics/PhysicsObject.h"

using namespace NCL;
using namespace CSC8503;

StateGameObject::StateGameObject() {
	counter = 0.0f;
	stateMachine = new StateMachine();

	StateUpdateFunction stateAfunction = [&](float dt, bool newState) -> void
		{
			this->MoveLeft(dt);
		}
	;
	StateUpdateFunction stateBfunction = [&](float dt, bool newState) -> void
		{
			this->MoveRight(dt);
		}
	;

	int stateA = stateMachine->AddState(stateAfunction);
	int stateB = stateMachine->AddState(stateBfunction);

	stateMachine->AddTransition(stateA, stateB, [&]() -> bool
		{
			return this->counter > 3.0f;
		}
	);

	stateMachine->AddTransition(stateA, stateB, [&]() -> bool
		{
			return this->counter < 0.0f;
		}
	);
}

StateGameObject::~StateGameObject() {
	delete stateMachine;
}

void StateGameObject::Update(float dt) {
	stateMachine->Update(dt);
}

void StateGameObject::MoveLeft(float dt) {
	GetPhysicsObject() -> AddForce({ -100 , 0 , 0 });
	counter += dt;
}

void StateGameObject::MoveRight(float dt) {
	GetPhysicsObject() -> AddForce({ 100 , 0 , 0 });
	counter -= dt;
}