#pragma once

// 88emuPlayer 전면 패널의 3D 패스 (OpenGL 3.3).
// RML이 그려진 뒤 버튼과 노브 위치에 입체 메시를 그린다. 클릭 판정은 기존 RML 그대로다.

#include "juce_opengl/juce_opengl.h"

#include "rmlElemValue.h"

#include "RmlUi/Core/Context.h"
#include "RmlUi/Core/Element.h"
#include "RmlUi/Core/ElementDocument.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

namespace juceRmlUi::panel3d
{
	using namespace juce;
	using namespace juce::gl;

	struct V3 { float x, y, z; };
	struct Vertex { V3 p, n; float r, g, b, a; };
	struct Material { float r, g, b, rough, metal, emit, alpha; };
	using Outline = std::vector<std::pair<float, float>>;

	constexpr float g_pi = 3.14159265f;

	struct Mesh
	{
		std::vector<Vertex> opaque, blended;

		static void tri(std::vector<Vertex>& _out, V3 _a, V3 _b, V3 _c, const Material& _m)
		{
			const V3 u{_b.x - _a.x, _b.y - _a.y, _b.z - _a.z};
			const V3 v{_c.x - _a.x, _c.y - _a.y, _c.z - _a.z};
			V3 n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
			const float l = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
			if(l <= 0.0f)
				return;
			const float s = (n.z < 0.0f ? -1.0f : 1.0f) / l;
			n = {n.x * s, n.y * s, n.z * s};
			for(const auto& p : {_a, _b, _c})
				_out.push_back({p, n, _m.r, _m.g, _m.b, _m.alpha});
		}

		// 윗면 모서리를 깎은 돌출 형상
		void extrude(const Outline& _o, float _cx, float _cy, float _z0, float _z1, float _bevel, const Material& _m)
		{
			const auto inset = [&](const std::pair<float, float>& _p, float _z)
			{
				const float dx = _p.first - _cx, dy = _p.second - _cy;
				const float l = std::max(std::sqrt(dx * dx + dy * dy), 0.001f);
				const float s = std::max(0.0f, l - _bevel) / l;
				return V3{_cx + dx * s, _cy + dy * s, _z};
			};
			for(size_t i = 0; i < _o.size(); ++i)
			{
				const auto& a = _o[i];
				const auto& b = _o[(i + 1) % _o.size()];
				const V3 a0{a.first, a.second, _z0}, b0{b.first, b.second, _z0};
				const V3 a1{a.first, a.second, _z1 - _bevel}, b1{b.first, b.second, _z1 - _bevel};
				const V3 a2 = inset(a, _z1), b2 = inset(b, _z1);
				tri(opaque, a0, b0, b1, _m);
				tri(opaque, a0, b1, a1, _m);
				tri(opaque, a1, b1, b2, _m);
				tri(opaque, a1, b2, a2, _m);
				tri(opaque, {_cx, _cy, _z1}, a2, b2, _m);
			}
		}

		void shadow(const Outline& _o, float _cx, float _cy, float _dy)
		{
			const Material m{0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.4f};
			for(size_t i = 0; i < _o.size(); ++i)
			{
				const auto& a = _o[i];
				const auto& b = _o[(i + 1) % _o.size()];
				tri(blended, {_cx, _cy + _dy, 0.1f}, {a.first, a.second + _dy, 0.1f}, {b.first, b.second + _dy, 0.1f}, m);
			}
		}
	};

	inline Outline circle(float _cx, float _cy, float _r, int _n, float _knurl = 0.0f)
	{
		Outline o;
		for(int i = 0; i < _n; ++i)
		{
			const float a = 2.0f * g_pi * static_cast<float>(i) / static_cast<float>(_n);
			const float r = _r * ((i & 1) ? 1.0f - _knurl : 1.0f);
			o.emplace_back(_cx + std::cos(a) * r, _cy + std::sin(a) * r);
		}
		return o;
	}

	inline Outline roundedRect(float _x, float _y, float _w, float _h, float _r)
	{
		Outline o;
		const float cx[4] = {_x + _w - _r, _x + _r, _x + _r, _x + _w - _r};
		const float cy[4] = {_y + _h - _r, _y + _h - _r, _y + _r, _y + _r};
		for(int c = 0; c < 4; ++c)
			for(int i = 0; i <= 3; ++i)
			{
				const float a = g_pi * 0.5f * (static_cast<float>(c) + static_cast<float>(i) / 3.0f);
				o.emplace_back(cx[c] + std::cos(a) * _r, cy[c] + std::sin(a) * _r);
			}
		return o;
	}

	// 화면에 보이고 다른 요소(메뉴, 툴팁)에 가리지 않은 경우에만 그린다
	inline Rml::Element* visibleElement(Rml::Context& _context, Rml::ElementDocument& _doc, const char* _id,
	                                   float& _x, float& _y, float& _w, float& _h)
	{
		auto* e = _doc.GetElementById(_id);
		if(!e)
			return nullptr;
		const auto pos = e->GetAbsoluteOffset(Rml::BoxArea::Border);
		const auto size = e->GetBox().GetSize(Rml::BoxArea::Border);
		if(size.x <= 0.0f || size.y <= 0.0f)
			return nullptr;
		_x = pos.x; _y = pos.y; _w = size.x; _h = size.y;
		for(auto* hit = _context.GetElementAtPoint({_x + _w * 0.5f, _y + _h * 0.5f}); hit; hit = hit->GetParentNode())
			if(hit == e)
				return e;
		return nullptr;
	}

	inline void buildPanel(Mesh& _mesh, Rml::Context& _context, Rml::ElementDocument& _doc)
	{
		const Material plastic{0.36f, 0.38f, 0.43f, 0.45f, 0.1f, 0.0f, 1.0f};
		const Material rubber{0.55f, 0.54f, 0.58f, 0.75f, 0.0f, 0.0f, 1.0f};
		const Material lit{1.0f, 0.36f, 0.02f, 0.35f, 0.0f, 0.75f, 1.0f};
		const Material ink{0.92f, 0.92f, 0.92f, 0.8f, 0.0f, 0.2f, 1.0f};
		float x, y, w, h;

		struct Rocker { const char* id; int arrow; };
		const Rocker rockers[] = {
			{"btInstL", -1}, {"btInstR", 1}, {"btLevelL", -1}, {"btLevelR", 1}, {"btPanL", -1}, {"btPanR", 1},
			{"btReverbL", -1}, {"btReverbR", 1}, {"btChorusL", -1}, {"btChorusR", 1},
			{"btKeyShiftL", -1}, {"btKeyShiftR", 1}, {"btMidiChL", -1}, {"btMidiChR", 1},
			{"btVibRateL", -1}, {"btVibRateR", 1}, {"btVibDepthL", -1}, {"btVibDepthR", 1},
			{"btVibDelayL", -1}, {"btVibDelayR", 1}, {"btUserInst", 0}, {"btSelect", 0}};
		const Rocker rounds[] = {{"btAll", 0}, {"btMute", 0}, {"btSc55Map", 0}, {"btSc88Map", 0},
			{"btPartL", -1}, {"btPartR", 1}};

		const auto arrow = [&](float _cx, float _cy, float _s, int _dir, float _z)
		{
			if(!_dir)
				return;
			const float d = static_cast<float>(_dir) * _s;
			Mesh::tri(_mesh.opaque, {_cx + d, _cy, _z}, {_cx - d, _cy - _s, _z}, {_cx - d, _cy + _s, _z}, ink);
		};

		for(const auto& b : rockers)
		{
			auto* e = visibleElement(_context, _doc, b.id, x, y, w, h);
			if(!e)
				continue;
			const bool down = e->IsClassSet("pressed");
			const float height = h * (down ? 0.2f : 0.55f);
			const auto o = roundedRect(x, y, w, h, h * 0.2f);
			_mesh.shadow(o, x + w * 0.5f, y + h * 0.5f, down ? h * 0.05f : h * 0.2f);
			_mesh.extrude(o, x + w * 0.5f, y + h * 0.5f, 0.2f, height, h * 0.2f, plastic);
			arrow(x + w * 0.5f, y + h * 0.5f, h * 0.22f, b.arrow, height + 0.3f);
		}
		for(const auto& b : rounds)
		{
			auto* e = visibleElement(_context, _doc, b.id, x, y, w, h);
			if(!e)
				continue;
			const bool down = e->IsClassSet("pressed");
			const float r = std::min(w, h) * 0.5f, cx = x + w * 0.5f, cy = y + h * 0.5f;
			const float height = r * (down ? 0.2f : 0.55f);
			const auto o = circle(cx, cy, r, 28);
			_mesh.shadow(o, cx, cy, down ? r * 0.08f : r * 0.22f);
			_mesh.extrude(o, cx, cy, 0.2f, height, r * 0.25f, e->IsClassSet("on") ? lit : rubber);
			arrow(cx, cy, r * 0.32f, b.arrow, height + 0.3f);
		}

		if(auto* e = visibleElement(_context, _doc, "outputVolume", x, y, w, h))
		{
			const float r = std::min(w, h) * 0.45f, cx = x + w * 0.5f, cy = y + h * 0.5f;
			const float lo = e->GetAttribute<float>("min", 0.0f), hi = e->GetAttribute<float>("max", 1.0f);
			const float t = hi > lo ? std::clamp((ElemValue::getValue(e) - lo) / (hi - lo), 0.0f, 1.0f) : 0.0f;
			const float a = (t * 270.0f - 225.0f) * g_pi / 180.0f;
			const Material knob{0.14f, 0.15f, 0.17f, 0.35f, 0.3f, 0.0f, 1.0f};
			const auto o = circle(cx, cy, r, 64, 0.06f);
			_mesh.shadow(o, cx, cy, r * 0.22f);
			_mesh.extrude(o, cx, cy, 0.2f, r * 0.7f, r * 0.14f, knob);
			const float px = cx + std::cos(a) * r * 0.55f, py = cy + std::sin(a) * r * 0.55f;
			const auto dot = circle(px, py, r * 0.1f, 10);
			_mesh.extrude(dot, px, py, r * 0.7f, r * 0.76f, r * 0.02f, ink);
		}
	}

	struct GlState { GLuint program = 0, vao = 0, vbo = 0; GLint screen = -1; };

	inline GLuint compile(GLenum _type, const char* _source)
	{
		const auto shader = glCreateShader(_type);
		glShaderSource(shader, 1, &_source, nullptr);
		glCompileShader(shader);
		GLint ok = 0;
		glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
		if(!ok)
		{
			glDeleteShader(shader);
			return 0;
		}
		return shader;
	}

	inline bool create(GlState& _s)
	{
		const char* vs = R"(#version 330 core
layout(location=0) in vec3 p; layout(location=1) in vec3 n; layout(location=2) in vec4 c;
uniform vec2 screen; out vec3 vn; out vec4 vc;
void main(){ vn=n; vc=c; float y=p.y-p.z*0.18;
 gl_Position=vec4(p.x/screen.x*2.0-1.0, 1.0-y/screen.y*2.0, -p.z/1000.0, 1.0); })";
		const char* fs = R"(#version 330 core
in vec3 vn; in vec4 vc; out vec4 o;
void main(){ vec3 n=normalize(vn); vec3 l=normalize(vec3(-0.45,-0.75,0.6)); vec3 v=normalize(vec3(0.0,0.2,1.0));
 float d=max(dot(n,l),0.0); float s=pow(max(dot(n,normalize(l+v)),0.0), 48.0)*0.7;
 vec3 col=vc.rgb*(0.42+0.75*d)+vec3(s);
 o=vec4(vc.a<0.99?vc.rgb:col, vc.a); })";
		const auto v = compile(GL_VERTEX_SHADER, vs);
		const auto f = compile(GL_FRAGMENT_SHADER, fs);
		if(!v || !f)
			return false;
		_s.program = glCreateProgram();
		glAttachShader(_s.program, v);
		glAttachShader(_s.program, f);
		glLinkProgram(_s.program);
		glDeleteShader(v);
		glDeleteShader(f);
		_s.screen = glGetUniformLocation(_s.program, "screen");
		glGenVertexArrays(1, &_s.vao);
		glGenBuffers(1, &_s.vbo);
		glBindVertexArray(_s.vao);
		glBindBuffer(GL_ARRAY_BUFFER, _s.vbo);
		const auto stride = static_cast<GLsizei>(sizeof(Vertex));
		for(GLuint i = 0; i < 3; ++i)
			glEnableVertexAttribArray(i);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(0));
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(sizeof(V3)));
		glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(sizeof(V3) * 2));
		return true;
	}

	// RML 접근 잠금을 잡은 렌더 스레드에서 호출한다
	inline void render(Rml::Context* _context, int _width, int _height)
	{
		if(!_context || _width <= 0 || _height <= 0)
			return;
		Mesh mesh;
		for(int i = 0; i < _context->GetNumDocuments(); ++i)
		{
			auto* doc = _context->GetDocument(i);
			if(doc && doc->GetElementById("hardwarePanel"))
				buildPanel(mesh, *_context, *doc);
		}
		if(mesh.opaque.empty())
			return;

		GLint oldProgram = 0, oldVao = 0, oldVbo = 0;
		glGetIntegerv(GL_CURRENT_PROGRAM, &oldProgram);
		glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &oldVao);
		glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &oldVbo);
		const auto depth = glIsEnabled(GL_DEPTH_TEST), blend = glIsEnabled(GL_BLEND), cull = glIsEnabled(GL_CULL_FACE);
		const auto scissor = glIsEnabled(GL_SCISSOR_TEST), stencil = glIsEnabled(GL_STENCIL_TEST);

		static std::map<void*, GlState> states;
		auto& s = states[OpenGLContext::getCurrentContext()];
		if(s.program == 0 || !glIsProgram(s.program))
			create(s);

		if(s.program)
		{
			glDisable(GL_CULL_FACE);
			glDisable(GL_SCISSOR_TEST);
			glDisable(GL_STENCIL_TEST);
			glUseProgram(s.program);
			glUniform2f(s.screen, static_cast<float>(_width), static_cast<float>(_height));
			glBindVertexArray(s.vao);
			glBindBuffer(GL_ARRAY_BUFFER, s.vbo);
			const auto draw = [](const std::vector<Vertex>& _v)
			{
				glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(_v.size() * sizeof(Vertex)), _v.data(), GL_STREAM_DRAW);
				glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(_v.size()));
			};
			// 그림자를 먼저, 깊이 없이
			glDisable(GL_DEPTH_TEST);
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			draw(mesh.blended);
			glDisable(GL_BLEND);
			glEnable(GL_DEPTH_TEST);
			glDepthMask(GL_TRUE);
			glDepthFunc(GL_LEQUAL);
			glClear(GL_DEPTH_BUFFER_BIT);
			draw(mesh.opaque);
		}

		const auto restore = [](GLenum _cap, GLboolean _on) { if(_on) glEnable(_cap); else glDisable(_cap); };
		restore(GL_DEPTH_TEST, depth);
		restore(GL_BLEND, blend);
		restore(GL_CULL_FACE, cull);
		restore(GL_SCISSOR_TEST, scissor);
		restore(GL_STENCIL_TEST, stencil);
		glUseProgram(static_cast<GLuint>(oldProgram));
		glBindVertexArray(static_cast<GLuint>(oldVao));
		glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(oldVbo));
	}
}
