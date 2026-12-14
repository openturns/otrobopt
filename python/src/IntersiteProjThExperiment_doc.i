%feature("docstring") OTROBOPT::IntersiteProjThExperiment
R"RAW(Monte-Carlo intersite-proj-th sequential space-filling design.

Implements the *mc-intersite-proj-th* from K. Crombecq, "Surrogate modelling
of noisy high-dimensional data", PhD thesis, Ghent University, 2011,
Chapter 2, Section 2.5.4.2, p. 58.

This method is adapted when the total number of samples are not known in advance
(where traditional one-shot experimental designs cannot be used) and will produce
good designs whatever the number of points generated.
It will perform well in all dimensions, and on top of that it is adapted
to sample domains defined by level-sets or meshes, not only box domains.

At each iteration, a number of uniform candidates proportional to the
current design size is drawn in the domain: :math:`k \cdot n` candidates,
where :math:`n` is the current design size and :math:`k` the number of
candidates generated per design point. The two combined space-filling
metrics are, for a design
:math:`P`:

- the intersite distance (Eq. 2.1), the smallest Euclidean distance
  between two design points:

  .. math::

      \mathrm{idist}(P) = \min_{p_i, p_j \in P} \|p_i - p_j\|_2

- the projected distance (Eq. 2.2), the smallest absolute
  single-coordinate difference between two design points:

  .. math::

      \mathrm{pdist}(P) = \min_{p_i, p_j \in P} \|p_i - p_j\|_{-\infty}
                       = \min_{p_i, p_j \in P} \min_k |p_{i,k} - p_{j,k}|

A candidate :math:`p` is scored against the current design :math:`P`
with the per-candidate versions
:math:`d_{\mathrm{inter}}(P, p) = \min_{p_i \in P} \|p_i - p\|_2` and
:math:`d_{\mathrm{proj}}(P, p) = \min_{p_i \in P} \|p_i - p\|_{-\infty}`
by (Eq. 2.7):

.. math::

    \mathrm{intersite-proj-th}(P, p) =
      \begin{cases}
        0 & \text{if } \min_{p_i \in P} \|p_i - p\|_{-\infty} < d_{\min} \\
        \min_{p_i \in P} \|p_i - p\|_2 & \text{otherwise}
      \end{cases}

with the projected-distance threshold :math:`d_{\min} = 2 \alpha / n`
in the reference :math:`[-1, 1]^d` cube. For a general bounded domain
with side lengths :math:`L_k`, per-dimension thresholds
:math:`d_{\min}^k = \alpha L_k / n` are used. Default :math:`\alpha=0.5`.

Candidates passing the threshold are ranked by intersite distance and
the one maximizing :math:`\min_{p_i \in P} \|p_i - p\|_2` is selected. If
no candidate passes the threshold, the equation scores every candidate
zero: the candidate maximizing the normalized projected distance
:math:`\min_{p_i, k} |p_k - p_{i,k}| / L_k` is then selected instead,
breaking ties by intersite distance. For example, with domain [0, 1],
initial design [0.5] and :math:`\alpha=1`, every candidate fails the
threshold and the fallback picks the candidate furthest from 0.5 in
projected distance.

The object holds the current design as its state. Calling *generate(n)*
selects *n* new points one by one from the current design and returns
only the new points, without modifying the state. Call *add* to append
points (generated or external) to the current design.

Parameters
----------
inputSample : :py:class:`openturns.Sample`
    Initial design :math:`P`. Points must lie inside *domain*.
    May be empty, in which case the first new point is drawn uniformly
    in the domain.
domain : :py:class:`openturns.Domain`
    Allowed region for new points. Only :py:class:`openturns.Interval`,
    :py:class:`openturns.MeshDomain` and :py:class:`openturns.LevelSet`
    are supported. Must be bounded (finite bounds) with strictly positive
    side lengths, i.e. upperBound > lowerBound component-wise
    (non-degenerate volume, not just non-empty).

Examples
--------
>>> import openturns as ot
>>> import otrobopt
>>> domain = ot.Interval([0.0, 0.0], [1.0, 1.0])
>>> x0 = ot.Sample([[0.5, 0.5]])
>>> algo = otrobopt.IntersiteProjThExperiment(x0, domain)
>>> for i in range(5):
...     x = algo.generate(3)
...     algo.add(x)
>>> fullX = algo.getInputSample()
)RAW"

// ---------------------------------------------------------------------

%feature("docstring") OTROBOPT::IntersiteProjThExperiment::generate
"Generate new points from the current design.

Does not modify the state: call *add* to append the returned points.

Parameters
----------
size : int
    Number of new points.

Returns
-------
newPoints : :py:class:`openturns.Sample`
    The newly selected points."

// ---------------------------------------------------------------------

%feature("docstring") OTROBOPT::IntersiteProjThExperiment::add
"Append points to the current design.

Parameters
----------
sample : :py:class:`openturns.Sample`
    Points to append, must lie inside the domain."

// ---------------------------------------------------------------------

%feature("docstring") OTROBOPT::IntersiteProjThExperiment::getInputSample
"Current design accessor.

Returns
-------
inputSample : :py:class:`openturns.Sample`
    Current design points (enlarged by *add*)."

%feature("docstring") OTROBOPT::IntersiteProjThExperiment::setInputSample
"Current design accessor.

Parameters
----------
inputSample : :py:class:`openturns.Sample`
    Initial design points, must lie inside the domain."

%feature("docstring") OTROBOPT::IntersiteProjThExperiment::getDomain
"Domain accessor.

Returns
-------
domain : :py:class:`openturns.Domain`
    Allowed region for new points (:py:class:`openturns.Interval`,
    :py:class:`openturns.MeshDomain` or :py:class:`openturns.LevelSet`)."

%feature("docstring") OTROBOPT::IntersiteProjThExperiment::setDomain
"Domain accessor.

Parameters
----------
domain : :py:class:`openturns.Domain`
    Allowed region (:py:class:`openturns.Interval`, :py:class:`openturns.MeshDomain` or :py:class:`openturns.LevelSet`)."

%feature("docstring") OTROBOPT::IntersiteProjThExperiment::getDistribution
"Candidate distribution accessor.

Returns
-------
distribution : :py:class:`openturns.Distribution`
    Uniform over the mesh for a :py:class:`openturns.MeshDomain`,
    uniform over the domain bounding box otherwise, by default."

%feature("docstring") OTROBOPT::IntersiteProjThExperiment::setDistribution
"Candidate distribution accessor.

Parameters
----------
distribution : :py:class:`openturns.Distribution`
    Custom candidate distribution, rejected outside the domain."

%feature("docstring") OTROBOPT::IntersiteProjThExperiment::getAlpha
"Alpha accessor.

Returns
-------
alpha : float
    Projected-distance threshold tolerance."

%feature("docstring") OTROBOPT::IntersiteProjThExperiment::setAlpha
"Alpha accessor.

Parameters
----------
alpha : float
    Non-negative threshold tolerance."

%feature("docstring") OTROBOPT::IntersiteProjThExperiment::getCandidateNumberFactor
"Candidate number factor accessor.

Returns
-------
factor : int
    Candidates per existing point at each iteration."

%feature("docstring") OTROBOPT::IntersiteProjThExperiment::setCandidateNumberFactor
"Candidate number factor accessor.

Parameters
----------
factor : int
    Positive number of candidates per existing point."

%feature("docstring") OTROBOPT::IntersiteProjThExperiment::getGenerationIndices
"Generation indices accessor.

Returns
-------
indices : :py:class:`openturns.Indices`
    End index of each generation."
