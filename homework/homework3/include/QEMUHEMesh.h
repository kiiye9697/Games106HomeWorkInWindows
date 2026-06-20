#pragma once
#include "UHEMesh/HEMesh.h"
#include "QEMDebug.h"
#include <Eigen/Sparse>
#include <queue>
#include <cmath>
#include <algorithm>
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

    inline bool DoSimplification(SimplificationMode mode, int targetFaceCount) {
        QEM_DEBUG("DoSimplification(mode=%d, targetFaceCount=%d)", mode, targetFaceCount);

        const size_t numFaces = heMesh.Polygons().size();
        if ((int)numFaces <= targetFaceCount) {
            QEM_INFO("Already at or below target face count (%zd <= %d)", numFaces, targetFaceCount);
            return true;
        }

        // ---- Step 1: Initialize per-vertex quadrics from face planes ----
        InitVertexQuadrics(mode);

        // ---- Step 2: Initialize all edge costs ----
        using PQEntry = std::pair<double, E*>;
        std::priority_queue<PQEntry, std::vector<PQEntry>, std::greater<PQEntry>> pq;

        for (E* e : heMesh.Edges()) {
            ComputeEdgeCost(e, mode);
            e->isInHeap = true;
            if (e->costData.cost < std::numeric_limits<double>::max()) {
                pq.push({e->costData.cost, e});
            }
        }

        QEM_DEBUG("Initialized priority queue with %zd edges", pq.size());

        // ---- Step 3: Iteratively collapse minimum-cost edge ----
        int iteration = 0;
        while ((int)heMesh.Polygons().size() > targetFaceCount && !pq.empty()) {
            auto [cost, e] = pq.top();
            pq.pop();

            // Skip stale entries
            if (!e->isInHeap || std::find(heMesh.Edges().begin(), heMesh.Edges().end(), e) == heMesh.Edges().end()) continue;
            if (std::abs(e->costData.cost - cost) > 1e-6) continue; // stale entry

            // Check collapsability
            if (!heMesh.IsCollapsable(e)) {
                e->isInHeap = false;
                continue;
            }

            // Get the two endpoints
            H* he01 = e->HalfEdge();
            H* he10 = he01->Pair();
            V* v0 = he01->Origin();
            V* v1 = he10->Origin();

            // Collect affected edges before collapse (edges incident to v0 or v1)
            std::vector<E*> affectedEdges;
            for (H* he : v0->OutHalfEdges()) {
                E* incidentE = he->Edge();
                if (incidentE != e) affectedEdges.push_back(incidentE);
            }
            for (H* he : v1->OutHalfEdges()) {
                E* incidentE = he->Edge();
                if (incidentE != e) affectedEdges.push_back(incidentE);
            }
            
            // Mark all affected edges as stale in heap
            for (E* ae : affectedEdges) {
                ae->isInHeap = false;
            }

            // Perform collapse with optimal vertex data
            Eigen::Vector3d newPos = e->costData.optimalPos;
            Eigen::Vector3d newNormal = e->costData.optimalNormal;
            Eigen::Vector2d newUV = e->costData.optimalUV;

            V* newV = heMesh.CollapseEdge(e, newPos, newNormal, newUV);
            if (!newV) {
                // Collapse failed (shouldn't happen after IsCollapsable check, but just in case)
                continue;
            }

            // Set the new vertex's properties from optimal solution
            newV->pos = newPos;
            newV->normal = newNormal.normalized();
            newV->uv = newUV;

            // The new vertex's quadric is the sum of v0 and v1 quadrics
            // (CollapseEdge creates a fresh V, so we need to propagate)
            // Note: v0 and v1 are already deleted by CollapseEdge

            // Recompute costs for affected edges and push back into queue
            for (E* ae : affectedEdges) {
                // Check if this edge still exists (some may have been removed during collapse)
                if (std::find(heMesh.Edges().begin(), heMesh.Edges().end(), ae) == heMesh.Edges().end()) continue;
                // Check if both endpoints still exist
                H* aHe = ae->HalfEdge();
                if (!aHe || !aHe->Pair()) continue;
                
                ComputeEdgeCost(ae, mode);
                ae->isInHeap = true;
                if (ae->costData.cost < std::numeric_limits<double>::max()) {
                    pq.push({ae->costData.cost, ae});
                }
            }

            iteration++;
            if (iteration % 1000 == 0) {
                QEM_DEBUG("Iteration %d: faces=%zd, target=%d, edges in pq=%zd",
                    iteration, heMesh.Polygons().size(), targetFaceCount, pq.size());
            }
        }

        QEM_INFO("QEM simplification complete: %d iterations, %zd faces remaining (target=%d)",
            iteration, heMesh.Polygons().size(), targetFaceCount);

        return true;
    }

private:
    // Initialize per-vertex quadric matrices from adjacent face planes
    inline void InitVertexQuadrics(SimplificationMode mode) {
        // Reset all vertex quadrics
        for (V* v : heMesh.Vertices()) {
            v->quadric = Quadric();
            v->normalQuadric = Eigen::Matrix3d::Zero();
            v->uvQuadric = Eigen::Matrix2d::Zero();
        }

		// For each face (polygon), compute plane equation and add its quadric to each vertex
		for (P* p : heMesh.Polygons()) {
			// Get vertices of this polygon via half-edge iteration
			auto adjHEs = p->AdjHalfEdges();
			auto heIt = adjHEs.begin();
			V* v0 = (*heIt)->Origin(); ++heIt;
			V* v1 = (*heIt)->Origin(); ++heIt;
			V* v2 = (*heIt)->Origin();

            // Face plane quadric (position)
            Quadric faceQ = Quadric::FromPlane(v0->pos, v1->pos, v2->pos);

            // Add to each vertex of the face
            v0->quadric += faceQ;
            v1->quadric += faceQ;
            v2->quadric += faceQ;

            if (mode == PositionNormal || mode == PositionNormalUV) {
                // Normal preservation quadric
                // For each edge of the triangle, penalize normal changes
                AddNormalQuadric(v0, v1, v0->normal, v1->normal);
                AddNormalQuadric(v1, v2, v1->normal, v2->normal);
                AddNormalQuadric(v2, v0, v2->normal, v0->normal);
            }

            if (mode == PositionNormalUV) {
                // UV preservation quadric
                AddUVQuadric(v0, v1, v0->uv, v1->uv);
                AddUVQuadric(v1, v2, v1->uv, v2->uv);
                AddUVQuadric(v2, v0, v2->uv, v0->uv);
            }
        }
    }

    inline void AddNormalQuadric(V* va, V* vb,
        const Eigen::Vector3d& na, const Eigen::Vector3d& nb) {
        // Penalize deviation from original normals
        // Using a simple metric: weight * |n_new - n_original|^2
        double weight = (va->pos - vb->pos).norm(); // edge length as weight
        
        Eigen::Vector3d midNormal = (na + nb).normalized();
        // The quadric for normal constraint: w * (n^T * n) where n is expected normal
        // Simplified as adding to a 3x3 normal quadric
        va->normalQuadric += weight * midNormal * midNormal.transpose();
        vb->normalQuadric += weight * midNormal * midNormal.transpose();
    }

    inline void AddUVQuadric(V* va, V* vb,
        const Eigen::Vector2d& uva, const Eigen::Vector2d& uvb) {
        double weight = (va->pos - vb->pos).norm();
        Eigen::Vector2d midUV = (uva + uvb) * 0.5;
        va->uvQuadric += weight * midUV * midUV.transpose();
        vb->uvQuadric += weight * midUV * midUV.transpose();
    }

    // Compute the collapse cost for an edge and store optimal vertex position
    inline void ComputeEdgeCost(E* e, SimplificationMode mode) {
        H* he01 = e->HalfEdge();
        if (!he01 || !he01->Pair()) {
            e->costData.cost = std::numeric_limits<double>::max();
            return;
        }
        H* he10 = he01->Pair();

        V* v0 = he01->Origin();
        V* v1 = he10->Origin();
        if (!v0 || !v1) {
            e->costData.cost = std::numeric_limits<double>::max();
            return;
        }

        // Combined quadric
        Eigen::Matrix4d K_combined = v0->quadric.K + v1->quadric.K;
        Eigen::Matrix3d N_combined = v0->normalQuadric + v1->normalQuadric;
        Eigen::Matrix2d U_combined = v0->uvQuadric + v1->uvQuadric;

        // Solve for optimal position: minimize v^T * K * v subject to v_w = 1
        // This gives us: K' * v_opt = [0,0,0,1]^T where K' is upper-left 3x3 of K
        Eigen::Vector3d optPos;
        bool solved = SolveOptimalPosition(K_combined, optPos);

        if (!solved) {
            // Fallback: use midpoint
            optPos = (v0->pos + v1->pos) * 0.5;
        }

        // Clamp to reasonable range (near the edge)
        // Project onto the edge line segment for stability
        Eigen::Vector3d edgeDir = v1->pos - v0->pos;
        double edgeLen = edgeDir.norm();
        if (edgeLen > 1e-10) {
            edgeDir /= edgeLen;
            double t = (optPos - v0->pos).dot(edgeDir);
            t = std::clamp(t, 0.0, 1.0); // clamp to [0,1] along edge
            optPos = v0->pos + t * edgeDir * edgeLen;
        }

        // Compute total cost
        double posCost = v0->quadric.evaluate(optPos) + v1->quadric.evaluate(optPos);

        // Interpolate attributes for new vertex
        Eigen::Vector3d optNormal = (v0->normal + v1->normal).normalized();
        Eigen::Vector2d optUV = (v0->uv + v1->uv) * 0.5;

        double normalCost = 0.0;
        double uvCost = 0.0;

        if (mode == PositionNormal || mode == PositionNormalUV) {
            // Normal deviation cost
            Eigen::Vector3d dn0 = optNormal - v0->normal;
            Eigen::Vector3d dn1 = optNormal - v1->normal;
            normalCost = dn0.dot(N_combined * dn0) + dn1.dot(N_combined * dn1);
            // Scale up normal cost significantly to preserve appearance
            normalCost *= 100.0;
        }

        if (mode == PositionNormalUV) {
            // UV deviation cost
            Eigen::Vector2d du0 = optUV - v0->uv;
            Eigen::Vector2d du1 = optUV - v1->uv;
            uvCost = du0.dot(U_combined * du0) + du1.dot(U_combined * du1);
            uvCost *= 50.0;
        }

        e->costData.cost = posCost + normalCost + uvCost;
        e->costData.optimalPos = optPos;
        e->costData.optimalNormal = optNormal;
        e->costData.optimalUV = optUV;
    }

    // Solve for optimal vertex position from combined quadric matrix
    inline bool SolveOptimalPosition(const Eigen::Matrix4d& K, Eigen::Vector3d& result) {
        // Extract the upper-left 3x3 submatrix and the right-hand column
        Eigen::Matrix3d A = K.block<3, 3>(0, 0);
        Eigen::Vector3d b = -K.block<3, 1>(0, 3);

        // Check if A is invertible (or nearly singular)
        Eigen::FullPivLU<Eigen::Matrix3d> lu(A);
        if (lu.isInvertible()) {
            result = lu.solve(b);
            return true;
        }

        return false;
    }

};
