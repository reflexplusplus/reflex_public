#include "../../../../include/reflex_ext/glx/functions/enter_exit.h"
#include "../../../../include/reflex_ext/glx/animation/playlist.h"
#include "../../../../include/reflex_ext/glx/animation/multi.h"




//
//implementation

REFLEX_BEGIN_INTERNAL(Reflex::GLX)

REFLEX_DECLARE_KEY32(entering);

constexpr Float kEnterExitFadeTime = 0.25f;

constexpr UInt32 kentering_opacity = Reflex::Detail::MergeHashes(kentering, kopacity);

Margin CollapseMargin(bool y, Margin margin)
{
	Detail::SetSize(y, margin.near, 0.0f);
	Detail::SetSize(y, margin.far, 0.0f);
	return margin;
}

Unretained <Animation> CreateEnterExitSizeAnimation(bool y, Float from, Float to, const Margin & margin_from, const Margin & margin_to)
{
	Float near_from = Detail::GetSize(y, margin_from.near);
	Float near_to = Detail::GetSize(y, margin_to.near);
	Float far_from = Detail::GetSize(y, margin_from.far);
	Float far_to = Detail::GetSize(y, margin_to.far);
	if (near_from == near_to && far_from == far_to)
	{
		return CreateMaxBoundsAnimation(kentering, y, from, to);
	}

	// Use the largest change to set the decay cutoff, even when only the margins move.
	Float range = Max(Abs(to - from), Max(Abs(near_to - near_from), Abs(far_to - far_from)));
	return CreateLogarithmicAnimation(0.0f, range, [=](Object & object, Float value)
	{
		Float x = value / range;
		Size max = kLarge;
		Detail::SetSize(y, max, RoundNearest(LinearInterpolate(x, from, to)));
		SetBounds(object, kentering, {}, max);

		Margin margin = margin_to;
		Detail::SetSize(y, margin.near, LinearInterpolate(x, near_from, near_to));
		Detail::SetSize(y, margin.far, LinearInterpolate(x, far_from, far_to));
		SetMargin(object, kentering, margin);
	}, 0.003f);
}

struct EnterExitState : public Reflex::Object
{
	REFLEX_IF_DEBUG(REFLEX_OBJECT(GLX::EnterExitState, Reflex::Object));

	enum Stage
	{
		kStageInit,
		kStageEntered,
		kStageExited,
	};

	explicit EnterExitState(GLX::Object & object)
		: mouse(object.PointerEnabled()),
		render(object.GetMod(kentering_opacity)->GetRender())
	{
	}

	bool Begin(GLX::Object & object, Stage target)
	{
		if (!SetFiltered(stage, target)) return false;

		Stop(object, kentering);
		return true;
	}

	Pair <bool> mouse;
	Stage stage = kStageInit;
	UInt8 flags = kEnterAnimationFade | kEnterAnimationSize;
	Detail::ComputedStyle::Render render;
};

void ApplyClip(Object & object, bool y, UInt8 flags)
{
	bool clip = !True(flags & kEnterNoClip);
	SetClip(object, kentering, !y && clip, y && clip);
}

void FinishEnter(Object & object)
{
	UnsetOpacity(object, kentering);
	UnsetClip(object, kentering);
	UnsetBounds(object, kentering);
	UnsetMargin(object, kentering);
	object.UnsetState(kentering);
}

void FinishExit(Object & object, bool detach, UInt8 flags)
{
	if (!detach && (flags & kEnterAnimationFade)) Detail::Hide(object);

	object.UnsetState(kentering);

	if (detach)
	{
		UnsetMargin(object, kentering);
		object.Detach();
	}
}

void EnterImpl(Object & object, UInt8 flags, bool animate)
{
	auto data = Data::Detail::AcquireProperty<EnterExitState>(object, kentering, object);
	data->flags = flags;
	bool first_enter = data->stage == EnterExitState::kStageInit;
	if (!data->Begin(object, EnterExitState::kStageEntered)) return;

	EnableMouse(object, data->mouse.a, data->mouse.b);
	Detail::Show(object);

	if (!animate)
	{
		FinishEnter(object);
		return;
	}

	auto playlist = REFLEX_CREATE(PlayList);
	auto multi = AddScene(*playlist, REFLEX_CREATE(Multi));

	if (flags & kEnterAnimationFade)
	{
		if (first_enter) SetOpacity(object, kentering, 0.0f, data->render);

		auto fade = CreateOpacityAnimation(kentering, 0.0f, 1.0f, data->render);
		fade->SetTime(kEnterExitFadeTime);
		fade->SetEasing(InterpolatedAnimation::kEaseIn2x);
		AddScene(multi, fade);
	}
	else
	{
		UnsetOpacity(object, kentering);
	}

	Margin margin_from{};
	if (!first_enter && (flags & kEnterAnimationSize))
	{
		object.ComputeLayout();
		margin_from = object.GetComputedStyle()->GetMargin();
	}

	UnsetBounds(object, kentering);
	UnsetMargin(object, kentering);

	if (flags & kEnterAnimationSize)
	{
		bool y = GetAxis(object.GetParent());
		ApplyClip(object, y, flags);

		Float from = first_enter ? 0.0f : Detail::GetSize(y, object.GetRect().size);
		Float to = Detail::GetSize(y, Detail::ComputeContentSize(object));
		auto margin_to = object.GetComputedStyle()->GetMargin();
		if (first_enter) margin_from = CollapseMargin(y, margin_to);

		multi->Add(CreateEnterExitSizeAnimation(y, from, to, margin_from, margin_to));
	}

	playlist->Add(CreateCallbackAnimation(&FinishEnter));
	object.SetState(kentering);
	Run(object, kentering, playlist);
}

void ExitImpl(Object & object, bool detach, UInt8 or_flags, bool animate)
{
	auto data = Data::Detail::AcquireProperty<EnterExitState>(object, kentering, object);
	if (!data->Begin(object, EnterExitState::kStageExited)) return;

	EnableMouse(object, false, true);
	UInt8 flags = data->flags | or_flags;

	if (!animate)
	{
		UnsetClip(object, kentering);
		SetOpacity(object, kentering, 0.0f, data->render);

		if (flags & kEnterAnimationSize)
		{
			SetBounds(object, kentering, {}, {});
			if (!detach)
			{
				object.ComputeLayout();
				bool y = GetAxis(object.GetParent());
				SetMargin(object, kentering, CollapseMargin(y, object.GetComputedStyle()->GetMargin()));
			}
		}

		FinishExit(object, detach, flags);
		return;
	}

	auto playlist = New<PlayList>();
	auto multi = AddScene(*playlist, New<Multi>());

	if (flags & kEnterAnimationFade)
	{
		auto fade = CreateOpacityAnimation(kentering, 1.0f, 0.0f, data->render);
		fade->SetTime(kEnterExitFadeTime);
		AddScene(multi, fade);
	}

	if (flags & kEnterAnimationSize)
	{
		bool y = GetAxis(object.GetParent());
		ApplyClip(object, y, flags);

		Float from = Detail::GetSize(y, object.GetRect().size);
		object.ComputeLayout();
		auto margin = object.GetComputedStyle()->GetMargin();
		AddScene(multi, CreateEnterExitSizeAnimation(y, from, 0.0f, margin, CollapseMargin(y, margin)));
	}

	playlist->Add(CreateCallbackAnimation([detach, flags](Object & object)
	{
		// A size-only exit keeps the attached content clipped at zero size.
		if (detach || (flags & kEnterAnimationFade)) UnsetClip(object, kentering);
		FinishExit(object, detach, flags);
	}));

	object.SetState(kentering);
	Run(object, kentering, playlist);
}

REFLEX_END_INTERNAL

void Reflex::GLX::Enter(Object & object, UInt8 flags)
{
	EnterImpl(object, flags, true);
}

void Reflex::GLX::Exit(Object & object, bool detach, UInt8 or_flags)
{
	ExitImpl(object, detach, or_flags, true);
}

void Reflex::GLX::SkipEnter(Object & object, UInt8 flags)
{
	EnterImpl(object, flags, false);
}

void Reflex::GLX::SkipExit(Object & object, bool detach, UInt8 or_flags)
{
	ExitImpl(object, detach, or_flags, false);
}

bool Reflex::GLX::HasEntered(const Object & object)
{
	if (auto data = object.QueryProperty<EnterExitState>(kentering))
	{
		return data->stage == EnterExitState::kStageEntered;
	}

	return false;
}
