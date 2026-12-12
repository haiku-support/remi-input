/*
 * Copyright 2026, HaikuRime contributors.
 * Distributed under the terms of the MIT License.
 */
#include "TestHarness.h"

#include "../src/platform/haiku/Composition.h"


using namespace haikurime;
using namespace haikurime::haiku;


namespace {


EngineResult
PreeditResult(const std::string& preedit)
{
	EngineResult result;
	result.consumed = true;
	result.snapshot.composition.preedit = preedit;
	result.snapshot.composition.cursorByte
		= static_cast<int32_t>(preedit.size());
	return result;
}


EngineResult
CommitResult(const std::string& commit)
{
	EngineResult result;
	result.consumed = true;
	result.hasCommit = true;
	result.commit = commit;
	return result;
}


} // namespace


HAR_TEST(CompositionStartsAndUpdates)
{
	CompositionManager composition;
	composition.Activate();
	composition.SetEngineGeneration(1);
	HAR_CHECK(composition.Phase() == CompositionPhase::kIdle);
	HAR_CHECK(!composition.IsComposing());

	std::vector<Action> actions = composition.ApplyEngineResult(1,
		PreeditResult("n"));
	HAR_CHECK_EQ(2u, actions.size());
	HAR_CHECK(actions[0].type == ActionType::kStarted);
	HAR_CHECK(actions[1].type == ActionType::kChanged);
	HAR_CHECK(!actions[1].confirmed);
	HAR_CHECK_EQ(std::string("n"), actions[1].text);
	HAR_CHECK(composition.IsComposing());
	HAR_CHECK(composition.Phase() == CompositionPhase::kComposing);
	const uint64_t token = composition.TransactionToken();
	HAR_CHECK(token != 0);

	actions = composition.ApplyEngineResult(1, PreeditResult("ni"));
	HAR_CHECK_EQ(1u, actions.size());
	HAR_CHECK(actions[0].type == ActionType::kChanged);
	HAR_CHECK_EQ(std::string("ni"), actions[0].text);
	HAR_CHECK_EQ(token, composition.TransactionToken());
}


HAR_TEST(CompositionCommitsOnce)
{
	CompositionManager composition;
	composition.Activate();
	composition.SetEngineGeneration(1);
	composition.ApplyEngineResult(1, PreeditResult("ni"));

	std::vector<Action> actions = composition.ApplyEngineResult(1,
		CommitResult("你"));
	HAR_CHECK_EQ(2u, actions.size());
	HAR_CHECK(actions[0].type == ActionType::kChanged);
	HAR_CHECK(actions[0].confirmed);
	HAR_CHECK_EQ(std::string("你"), actions[0].text);
	HAR_CHECK(actions[1].type == ActionType::kStopped);
	HAR_CHECK(!composition.IsComposing());
	HAR_CHECK(composition.Current().preedit.empty());

	actions = composition.EngineLost();
	HAR_CHECK(actions.empty());
}


HAR_TEST(CompositionSynthesizesStartedForBareCommit)
{
	CompositionManager composition;
	composition.Activate();
	composition.SetEngineGeneration(1);

	std::vector<Action> actions = composition.ApplyEngineResult(1,
		CommitResult("，"));
	HAR_CHECK_EQ(3u, actions.size());
	HAR_CHECK(actions[0].type == ActionType::kStarted);
	HAR_CHECK(actions[1].type == ActionType::kChanged);
	HAR_CHECK(actions[1].confirmed);
	HAR_CHECK_EQ(std::string("，"), actions[1].text);
	HAR_CHECK(actions[2].type == ActionType::kStopped);
	HAR_CHECK(!composition.IsComposing());
}


HAR_TEST(CompositionPassThroughCancels)
{
	CompositionManager composition;
	composition.Activate();
	composition.SetEngineGeneration(1);
	composition.ApplyEngineResult(1, PreeditResult("ni"));

	EngineResult declined;
	declined.consumed = false;
	std::vector<Action> actions = composition.ApplyEngineResult(1, declined);
	HAR_CHECK_EQ(1u, actions.size());
	HAR_CHECK(actions[0].type == ActionType::kStopped);
	HAR_CHECK(!composition.IsComposing());
}


HAR_TEST(CompositionRejectsStaleGeneration)
{
	CompositionManager composition;
	composition.Activate();
	composition.SetEngineGeneration(1);
	composition.SetEngineGeneration(7);
	composition.ApplyEngineResult(7, PreeditResult("ni"));

	std::vector<Action> actions = composition.ApplyEngineResult(8,
		CommitResult("你"));
	HAR_CHECK(actions.empty());
	HAR_CHECK(composition.IsComposing());
	HAR_CHECK_EQ(std::string("ni"), composition.Current().preedit);
}


HAR_TEST(CompositionRejectsInvalidCommit)
{
	CompositionManager composition;
	composition.Activate();
	composition.SetEngineGeneration(1);
	composition.ApplyEngineResult(1, PreeditResult("ni"));

	std::vector<Action> actions = composition.ApplyEngineResult(1,
		CommitResult("\xff"));
	HAR_CHECK_EQ(1u, actions.size());
	HAR_CHECK(actions[0].type == ActionType::kStopped);
	HAR_CHECK(!composition.IsComposing());
}


HAR_TEST(CompositionRejectsInvalidOffsets)
{
	CompositionManager composition;
	composition.Activate();
	composition.SetEngineGeneration(1);
	composition.ApplyEngineResult(1, PreeditResult("ni"));

	EngineResult result = PreeditResult("n\xc7\x90");
	result.snapshot.composition.cursorByte = 2;	/* inside ǐ */
	std::vector<Action> actions = composition.ApplyEngineResult(1, result);
	HAR_CHECK_EQ(1u, actions.size());
	HAR_CHECK(actions[0].type == ActionType::kStopped);
	HAR_CHECK(!composition.IsComposing());
}


HAR_TEST(CompositionClientStoppedClearsWithoutEcho)
{
	CompositionManager composition;
	composition.Activate();
	composition.SetEngineGeneration(1);
	composition.ApplyEngineResult(1, PreeditResult("ni"));

	std::vector<Action> actions = composition.ClientStopped();
	HAR_CHECK(actions.empty());
	HAR_CHECK(!composition.IsComposing());
	HAR_CHECK(composition.Current().preedit.empty());

	const uint64_t token = composition.TransactionToken();
	actions = composition.ApplyEngineResult(1, PreeditResult("h"));
	HAR_CHECK_EQ(2u, actions.size());
	HAR_CHECK(composition.TransactionToken() > token);
}


HAR_TEST(CompositionEngineLossAndRecovery)
{
	CompositionManager composition;
	composition.Activate();
	composition.SetEngineGeneration(1);
	composition.SetEngineGeneration(3);
	composition.ApplyEngineResult(3, PreeditResult("ni"));

	std::vector<Action> actions = composition.EngineLost();
	HAR_CHECK_EQ(1u, actions.size());
	HAR_CHECK(actions[0].type == ActionType::kStopped);
	HAR_CHECK(composition.Phase() == CompositionPhase::kRecovering);

	actions = composition.EngineReady(4);
	HAR_CHECK(actions.empty());
	HAR_CHECK(composition.Phase() == CompositionPhase::kIdle);

	actions = composition.ApplyEngineResult(3, CommitResult("你"));
	HAR_CHECK(actions.empty());
	HAR_CHECK_EQ(0u, composition.EngineGeneration() - 4);
}


HAR_TEST(CompositionDeactivateStops)
{
	CompositionManager composition;
	composition.Activate();
	composition.SetEngineGeneration(1);
	composition.ApplyEngineResult(1, PreeditResult("ni"));

	std::vector<Action> actions = composition.Deactivate();
	HAR_CHECK_EQ(1u, actions.size());
	HAR_CHECK(actions[0].type == ActionType::kStopped);
	HAR_CHECK(composition.Phase() == CompositionPhase::kInactive);

	actions = composition.ApplyEngineResult(1, PreeditResult("n"));
	HAR_CHECK(actions.empty());
}


HAR_TEST(CompositionInlineOnlyPropagates)
{
	CompositionManager composition;
	composition.Activate();
	composition.SetEngineGeneration(1);
	composition.SetInlineOnly(true);
	std::vector<Action> actions = composition.ApplyEngineResult(1,
		PreeditResult("n"));
	HAR_CHECK_EQ(2u, actions.size());
	HAR_CHECK(actions[0].inlineOnly);
	HAR_CHECK(actions[1].inlineOnly);
}


HAR_TEST(CompositionEmptyPreeditIsNoOp)
{
	CompositionManager composition;
	composition.Activate();
	composition.SetEngineGeneration(1);
	std::vector<Action> actions = composition.ApplyEngineResult(1,
		PreeditResult(""));
	HAR_CHECK(actions.empty());
	HAR_CHECK(!composition.IsComposing());
}
