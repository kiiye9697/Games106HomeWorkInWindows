#pragma once
#include "UHEMesh/HEMesh.h"
#include "QEMDebug.h"
#include <Eigen/Sparse>
#include <queue>
#include <cmath>
#include "assimp_helper.h"

class QEM
{
public:
	enum SimplificationMode
	{
		Position,
		PositionNormal,
		PositionNormalUV
	};

	class V;
	class E;
	using TraitsVEP = Ubpa::HEMeshTraits_EmptyPH<V, E>;
	using P = TraitsVEP::P;
	using H = TraitsVEP::H;
	using HEMesh = Ubpa::HEMesh<TraitsVEP>;

	// 4x4 Quadric error matrix (symmetric, store as 10 unique values or full 4x4)
	struct Quadric {
		Eigen::Matrix4d K; // Fundamental error quadric

		Quadric() : K(Eigen::Matrix4d::Zero()) {}

		void operator+=(const Quadric& other) { K += other.K; }

		double evaluate(const Eigen::Vector3d& v) const {
			Eigen::Vector4d p(v.x(), v.y(), v.z(), 1.0);
			return p.transpose() * K * p;
		}

		double evaluate(const Eigen::Vector4d& p) const {
			return p.transpose() * K * p;
		}

		static Quadric FromPlane(const Eigen::Vector3d& p0,
			const Eigen::Vector3d& p1,
			const Eigen::Vector3d& p2) {
			Quadric q;
			Eigen::Vector3d n = ((p1 - p0).cross(p2 - p0)).normalized();
			double d = -n.dot(p0);
			Eigen::Vector4d p(n.x(), n.y(), n.z(), d);
			q.K = p * p.transpose();
			return q;
		}
	};

	class V : public Ubpa::TVertex<TraitsVEP>
	{
	public:
		V(Eigen::Vector3d pos, Eigen::Vector3d normal, Eigen::Vector2d uv) :
		  pos(pos), normal(normal), uv(uv)
		{}

		V() :
		    pos(Eigen::Vector3d::Zero())
		{}
		Eigen::Vector3d pos;
		Eigen::Vector3d normal;
		Eigen::Vector2d uv;

		// QEM attributes: fundamental error quadric matrix
		Quadric quadric;

		// Extended attributes for PositionNormal and PositionNormalUV modes
		// Normal quadric (3x3 for normal deviation)
		Eigen::Matrix3d normalQuadric;
		// UV quadric (2x2 for UV deviation)
		Eigen::Matrix2d uvQuadric;
	};

	struct EdgeCost {
		double cost;
		Eigen::Vector3d optimalPos;
		Eigen::Vector3d optimalNormal;
		Eigen::Vector2d optimalUV;

		EdgeCost() : cost(std::numeric_limits<double>::max()),
			optimalPos(Eigen::Vector3d::Zero()),
			optimalNormal(Eigen::Vector3d::Zero()),
			optimalUV(Eigen::Vector2d::Zero()) {}

		bool operator>(const EdgeCost& other) const {
			return cost > other.cost;
		}
	};

	class E : public Ubpa::TEdge<TraitsVEP>
	{
	public:
		// QEM edge attribute: pre-computed collapse cost and optimal vertex
		EdgeCost costData;
		bool isInHeap; // tracking flag for priority queue validity
	};

private:
	HEMesh heMesh;

public:
    inline void PrintMesh()
	{
		QEM_DEBUG("HEMesh statistics:");
		QEM_DEBUG(" - Validity: %s", heMesh.IsValid() ? "Valid" : "Invalid");
		QEM_DEBUG(" - TriMesh: %s", heMesh.IsTriMesh() ? "True" : "False");

		QEM_DEBUG(" - Vertices: %zd", heMesh.Vertices().size());
		for (auto v : heMesh.Vertices())
		{
			QEM_DEBUG("   - %zd (%zx): he=%zd pos=(%lf, %lf, %lf)",
				heMesh.Index(v), v, heMesh.Index(v->HalfEdge()), v->pos[0], v->pos[1], v->pos[2]);
		}

		QEM_DEBUG(" - Half edges: %zd", heMesh.HalfEdges().size());
		for (auto he : heMesh.HalfEdges())
		{
			QEM_DEBUG("   - %zd (%zx):", heMesh.Index(he), he);

			std::string polygonStr;
			if (he->Polygon() != nullptr)
			{
				polygonStr = std::to_string(heMesh.Index(he->Polygon()));
			}
			else
			{
				polygonStr = "(nullptr)";
			}
			
			QEM_DEBUG(
			    "     - origin=%zd, edge=%zd, polygon=%s",
			    heMesh.Index(he->Origin()),
			    heMesh.Index(he->Edge()),
			    polygonStr.c_str()
			);

			QEM_DEBUG(
			    "     - next=%zd, pair=%zd",
			    heMesh.Index(he->Next()),
			    heMesh.Index(he->Pair()));
		}

		QEM_DEBUG(" - Edges: %zd", heMesh.Edges().size());
		for (auto e : heMesh.Edges())
		{
			QEM_DEBUG("   - %zd (%zx): he=%zd", heMesh.Index(e), e, heMesh.Index(e->HalfEdge()));
		}
			
		QEM_DEBUG(" - Polygons: %zd", heMesh.Polygons().size());
		for (auto p : heMesh.Polygons())
		{
			QEM_DEBUG("   - %zd (%zx): he=%zd", heMesh.Index(p), p, heMesh.Index(p->HalfEdge()));
		}

		auto boundaries = heMesh.Boundaries();
		QEM_DEBUG(" - Bounaries: %zd", boundaries.size());
		for (auto b : boundaries)
		{
			std::string out = "";

			for (auto he : b->NextLoop())
			{
				out += std::to_string(heMesh.Index(he->Origin()));
				out += "-";
			}

			out += std::to_string(heMesh.Index(b->Origin()));
			QEM_DEBUG("   - %s", out.c_str());
		}
	}

public:
	inline void ImportMesh(const Mesh& mesh)
	{
		heMesh.Clear();

		for (size_t i = 0; i < mesh.V.rows(); i++)
		{
			heMesh.AddVertex(mesh.V.row(i), mesh.N.row(i), mesh.UV.row(i));
		}

		for (size_t fIndex = 0; fIndex < mesh.F.rows(); fIndex++)
		{
			std::array<HEMesh::H *, 3> heLoop;
			for (size_t i = 0; i < 3; i++)
			{
				size_t next = (i + 1) % 3;
				assert(mesh.F(fIndex, i) != mesh.F(fIndex, next));
				auto *u  = heMesh.Vertices()[mesh.F(fIndex, i)];
				auto *v  = heMesh.Vertices()[mesh.F(fIndex, next)];
				auto *he = u->HalfEdgeTo(v);
				if (!he)
				{
					he = heMesh.AddEdge(u, v)->HalfEdge();
				}
					
				heLoop[i] = he;
			}
			auto *p = heMesh.AddPolygon(heLoop);
			assert(p != nullptr);
		}
        
        // PrintMesh();
	}

	inline Mesh ExportMesh(bool delineateBounaries = false)
	{
		Mesh mesh;
		
		mesh.F.resize(heMesh.Polygons().size(), 3);
		mesh.V.resize(heMesh.Vertices().size(), 3);
		mesh.N.resize(heMesh.Vertices().size(), 3);
		mesh.UV.resize(heMesh.Vertices().size(), 2);

		for (size_t i = 0; i < heMesh.Vertices().size(); i++)
		{
			mesh.V.row(i) = heMesh.Vertices()[i]->pos;
			mesh.N.row(i) = heMesh.Vertices()[i]->normal;
			mesh.UV.row(i) = heMesh.Vertices()[i]->uv;
		}

		for (size_t i = 0; i < heMesh.Polygons().size(); i++)
		{
			auto tri = heMesh.Polygons()[i];
			auto triHeIt = tri->AdjHalfEdges().begin();

			for (int j = 0; j < 3; j++)
			{
				mesh.F(i, j) = heMesh.Index(triHeIt->Origin());
				triHeIt++;
			}

			assert(triHeIt == tri->AdjHalfEdges().end());
		}

		if (delineateBounaries)
		{
            QEM_INFO("Delineate boundary feature is used. Recommend to turn wireframe view off to avoid overlapping.");
			auto boundaries = heMesh.Boundaries();
			for (auto b : boundaries)
			{
				for (auto he : b->NextLoop())
				{
					mesh.overlayEdges.push_back(std::make_tuple(
					    he->Origin()->pos, he->Next()->Origin()->pos,
					    Eigen::RowVector3d(1.0, 0.0, 0.0)));

				}
			}
		}

		return mesh;
	}

public:
	// TODO: Implement QEM (Quadric Error Metrics) mesh simplification.
	//
	// Reference: Garland & Heckbert, "Surface Simplification Using Quadric Error Metrics" (1997).
	//
	// Suggested steps:
	//   1. Initialize per-vertex quadric matrices: for each face, compute the
	//      plane quadric K = p*p^T (p = (a,b,c,d) plane equation) and add it to
	//      every vertex of that face. (See Quadric::FromPlane above.)
	//   2. For every edge, compute the collapse cost = v^T (K0+K1) v and solve
	//      for the optimal new position (minimize the quadric error). Push all
	//      edges into a min-priority-queue keyed by cost.
	//   3. Iteratively pop the minimum-cost edge, collapse it to the optimal
	//      vertex, and update the quadric of the new vertex (K_new = K0 + K1).
	//      Recompute costs of all edges affected by the collapse and push them
	//      back into the queue. Repeat until face count <= targetFaceCount.
	//   4. Handle stale priority-queue entries: an edge may appear multiple
	//      times with outdated costs after collapses. Use the E::isInHeap flag
	//      and/or compare the stored cost to skip stale entries.
	//
	// The three modes should progressively preserve more attributes:
	//   - Position        : position quadric only.
	//   - PositionNormal  : + a normal-deviation term (see V::normalQuadric).
	//   - PositionNormalUV: + a UV-deviation term (see V::uvQuadric).
	//
	// Useful HEMesh API:
	//   heMesh.Polygons() / Vertices() / Edges() / HalfEdges() / Boundaries()
	//   heMesh.IsCollapsable(E*) -> bool
	//   heMesh.CollapseEdge(E*, Eigen::Vector3d pos, Eigen::Vector3d normal,
	//                        Eigen::Vector2d uv) -> V*
	//   vertex->OutHalfEdges(), halfedge->Origin()/Pair()/Edge()/Next()/Polygon()
	//   polygon->AdjHalfEdges()
	//
	// Return true on success, false if simplification could not be performed.
	inline bool DoSimplification(SimplificationMode mode, int targetFaceCount) {
		QEM_DEBUG("DoSimplification(mode=%d, targetFaceCount=%d)", mode, targetFaceCount);

		// TODO: implement QEM mesh simplification here.

		return false;
	}

};
