#include "raytrace.h"
#include "bsp_types.h"
#include <math.h>
#include <vector>
#include <algorithm>

// BVH Globals
std::vector<BVHTriangle> g_BVHTriangles;
std::vector<BVHNode> g_BVHNodes;
int g_RootNode = -1;

// Forward declarations
void BuildBVH_Recursive_Internal(int nodeIdx, int firstTri, int triCount);
bool IntersectAABB(const Vector& orig, const Vector& invDir, const Vector& mins, const Vector& maxs, float maxT);
bool TestLineBVH(int nodeIdx, const Vector& start, const Vector& dir, float maxDist, int skipFace);

// Ray-Triangle intersection (Moller-Trumbore algorithm)
bool RayTriangleIntersect(const Vector& orig, const Vector& dir, const Vector& v0, const Vector& v1, const Vector& v2, float& t)
{
    Vector edge1 = v1 - v0;
    Vector edge2 = v2 - v0;
    Vector pvec = CrossProduct(dir, edge2);
    float det = DotProduct(edge1, pvec);

    if (det > -1e-6f && det < 1e-6f) return false;
    float invDet = 1.0f / det;

    Vector tvec = orig - v0;
    float u = DotProduct(tvec, pvec) * invDet;
    if (u < 0.0f || u > 1.0f) return false;

    Vector qvec = CrossProduct(tvec, edge1);
    float v = DotProduct(dir, qvec) * invDet;
    if (v < 0.0f || u + v > 1.0f) return false;

    t = DotProduct(edge2, qvec) * invDet;
    return (t > 1e-6f);
}

// Internal ray structure for optimized traversal
struct LocalRay_t {
    Vector start;
    Vector dir;
    Vector invDir;
    float maxDist;
};

// Iterative BVH traversal with a small stack
bool TestLine(const Vector& start, const Vector& end, int skipFace)
{
    if (g_RootNode == -1) return true;
    
    Vector delta = end - start;
    float distSq = delta.LengthSqr();
    if (distSq < 1e-8f) return true;
    
    float dist = sqrtf(distSq);
    Vector dir = delta * (1.0f / dist);
    
    LocalRay_t ray;
    ray.start = start;
    ray.dir = dir;
    ray.maxDist = dist;
    
    // Guard against division by zero for axis-aligned rays
    ray.invDir.x = (fabsf(dir.x) > 1e-12f) ? (1.0f / dir.x) : 1e12f;
    ray.invDir.y = (fabsf(dir.y) > 1e-12f) ? (1.0f / dir.y) : 1e12f;
    ray.invDir.z = (fabsf(dir.z) > 1e-12f) ? (1.0f / dir.z) : 1e12f;

    // Stack for iterative traversal
    int stack[64];
    int stackPtr = 0;
    stack[stackPtr++] = g_RootNode;

    while (stackPtr > 0)
    {
        int nodeIdx = stack[--stackPtr];
        const BVHNode& node = g_BVHNodes[nodeIdx];

        // AABB test
        float tmin = 0.0f, tmax = ray.maxDist;
        
        float t1 = (node.mins.x - ray.start.x) * ray.invDir.x;
        float t2 = (node.maxs.x - ray.start.x) * ray.invDir.x;
        tmin = fmaxf(tmin, fminf(t1, t2));
        tmax = fminf(tmax, fmaxf(t1, t2));
        
        t1 = (node.mins.y - ray.start.y) * ray.invDir.y;
        t2 = (node.maxs.y - ray.start.y) * ray.invDir.y;
        tmin = fmaxf(tmin, fminf(t1, t2));
        tmax = fminf(tmax, fmaxf(t1, t2));
        
        t1 = (node.mins.z - ray.start.z) * ray.invDir.z;
        t2 = (node.maxs.z - ray.start.z) * ray.invDir.z;
        tmin = fmaxf(tmin, fminf(t1, t2));
        tmax = fminf(tmax, fmaxf(t1, t2));

        if (tmax < tmin || tmax < 0) continue;

        if (node.count > 0) // Leaf
        {
            int firstTri = -(node.left + 1);
            for (int i = 0; i < node.count; i++)
            {
                const BVHTriangle& tri = g_BVHTriangles[firstTri + i];
                if (tri.faceIndex == skipFace) continue;
                
                float t;
                if (RayTriangleIntersect(ray.start, ray.dir, tri.v[0], tri.v[1], tri.v[2], t))
                {
                    // Fix 1: Check if hit is between start and end with a small epsilon
                    // Using a larger epsilon (1e-2) to avoid precision issues with coplanar faces
                    if (t > 1e-2f && t < ray.maxDist - 1e-2f) return false;
                }
            }
        }
        else // Branch
        {
            // Fix 5 (Optimization): Only push children that are actually hit by the ray
            // and push the closer one last (so it's popped first)
            int left = node.left;
            int right = node.left + 1;
            
            // For now, we push both, but the AABB test at the top of the loop will handle it.
            // To optimize, we could test AABBs here and only push hits.
            stack[stackPtr++] = right;
            stack[stackPtr++] = left;
        }
    }

    return true;
}

void BuildRayTraceStructure()
{
    printf("Building BVH...\n");
    g_BVHTriangles.clear();
    g_BVHNodes.clear();
    
    // 1. Collect all triangles
    for (int i = 0; i < numfaces; i++)
    {
        dface_t* f = &g_dfaces[i];
        if (f->area <= 0) continue;
        
        int firstEdge = f->firstedge;
        int numEdges = f->numedges;
        if (numEdges < 3) continue;

        int surfedge0 = g_dsurfedges[firstEdge];
        int edgeIdx0 = (surfedge0 > 0) ? surfedge0 : -surfedge0;
        int vIdx0 = (surfedge0 > 0) ? g_dedges[edgeIdx0].v[0] : g_dedges[edgeIdx0].v[1];
        Vector& v0 = g_dverts[vIdx0];

        for (int j = 1; j < numEdges - 1; j++)
        {
            int surfedge1 = g_dsurfedges[firstEdge + j];
            int edgeIdx1 = (surfedge1 > 0) ? surfedge1 : -surfedge1;
            int vIdx1 = (surfedge1 > 0) ? g_dedges[edgeIdx1].v[0] : g_dedges[edgeIdx1].v[1];
            
            int surfedge2 = g_dsurfedges[firstEdge + j + 1];
            int edgeIdx2 = (surfedge2 > 0) ? surfedge2 : -surfedge2;
            int vIdx2 = (surfedge2 > 0) ? g_dedges[edgeIdx2].v[0] : g_dedges[edgeIdx2].v[1];
            
            BVHTriangle tri;
            tri.v[0] = v0;
            tri.v[1] = g_dverts[vIdx1];
            tri.v[2] = g_dverts[vIdx2];
            tri.faceIndex = i;
            g_BVHTriangles.push_back(tri);
        }
    }
    
    printf("Collected %d triangles.\n", (int)g_BVHTriangles.size());
    
    if (g_BVHTriangles.empty())
    {
        g_RootNode = -1;
        return;
    }

    // Pre-reserve to avoid reallocation during recursive build
    g_BVHNodes.reserve(g_BVHTriangles.size() * 2);
    
    // Allocate root node
    g_RootNode = (int)g_BVHNodes.size();
    g_BVHNodes.push_back(BVHNode());
    
    // Build hierarchy
    BuildBVH_Recursive_Internal(g_RootNode, 0, (int)g_BVHTriangles.size());
        
    printf("BVH built with %d nodes.\n", (int)g_BVHNodes.size());
}

void BuildBVH_Recursive_Internal(int nodeIdx, int firstTri, int triCount)
{
    // Calculate AABB for this node
    Vector nodeMins(1e30f, 1e30f, 1e30f);
    Vector nodeMaxs(-1e30f, -1e30f, -1e30f);
    
    for (int i = 0; i < triCount; i++)
    {
        const BVHTriangle& tri = g_BVHTriangles[firstTri + i];
        for (int v = 0; v < 3; v++)
        {
            for (int k = 0; k < 3; k++)
            {
                if (tri.v[v][k] < nodeMins[k]) nodeMins[k] = tri.v[v][k];
                if (tri.v[v][k] > nodeMaxs[k]) nodeMaxs[k] = tri.v[v][k];
            }
        }
    }
    
    g_BVHNodes[nodeIdx].mins = nodeMins;
    g_BVHNodes[nodeIdx].maxs = nodeMaxs;
    
    if (triCount <= 4) // Leaf node threshold
    {
        g_BVHNodes[nodeIdx].left = -(firstTri + 1);
        g_BVHNodes[nodeIdx].count = triCount;
        return;
    }
    
    // Split on the largest axis
    Vector size = nodeMaxs - nodeMins;
    int axis = 0;
    if (size.y > size.x) axis = 1;
    if (size.z > size[axis]) axis = 2;
    
    float splitPos = nodeMins[axis] + size[axis] * 0.5f;
    
    // Partition triangles
    int i = 0, j = triCount - 1;
    while (i <= j)
    {
        float center = (g_BVHTriangles[firstTri + i].v[0][axis] + 
                        g_BVHTriangles[firstTri + i].v[1][axis] + 
                        g_BVHTriangles[firstTri + i].v[2][axis]) / 3.0f;
        if (center < splitPos)
            i++;
        else
        {
            std::swap(g_BVHTriangles[firstTri + i], g_BVHTriangles[firstTri + j]);
            j--;
        }
    }
    
    // If partition failed, force split
    if (i == 0 || i == triCount) i = triCount / 2;
    
    // Allocate children as a contiguous pair
    int childrenIdx = (int)g_BVHNodes.size();
    g_BVHNodes.push_back(BVHNode()); // left
    g_BVHNodes.push_back(BVHNode()); // right
    
    g_BVHNodes[nodeIdx].left = childrenIdx;
    g_BVHNodes[nodeIdx].count = 0;
    
    // Recurse to fill children
    BuildBVH_Recursive_Internal(childrenIdx, firstTri, i);
    BuildBVH_Recursive_Internal(childrenIdx + 1, firstTri + i, triCount - i);
}
